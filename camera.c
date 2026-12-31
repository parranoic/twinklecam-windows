#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <winusb.h>
#include <setupapi.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <setjmp.h>
#include <string.h>
#pragma comment(lib,"winusb")
#pragma comment(lib,"setupapi")
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
static HANDLE device;
static WINUSB_INTERFACE_HANDLE usb;
static __declspec(thread) jmp_buf *capture_error;
static __declspec(thread) DWORD capture_status;
static void fail(const char *where) {
    capture_status=GetLastError();
    if(!capture_status)capture_status=ERROR_GEN_FAILURE;
    if(capture_error)longjmp(*capture_error,1);
    fprintf(stderr,"%s: Windows error %lu\n",where,capture_status);
    exit(1);
}
static void open_camera(void) {
    const GUID guid={0x89a73594,0x264c,0x4d16,{0x90,0x62,0xd8,0x60,0x81,0xb2,0x90,0xb5}};
    HDEVINFO devices=SetupDiGetClassDevsA(&guid,NULL,NULL,DIGCF_PRESENT|DIGCF_DEVICEINTERFACE);
    SP_DEVICE_INTERFACE_DATA iface={sizeof(iface)};
    for(DWORD i=0;;i++) {
        if(!SetupDiEnumDeviceInterfaces(devices,NULL,&guid,i,&iface)){DWORD e=GetLastError();SetupDiDestroyDeviceInfoList(devices);SetLastError(e);fail("Find OV518+ video interface");}
        char buf[4096];
        PSP_DEVICE_INTERFACE_DETAIL_DATA_A detail=(void*)buf;
        detail->cbSize=sizeof(*detail);
        if(!SetupDiGetDeviceInterfaceDetailA(devices,&iface,detail,sizeof(buf),NULL,NULL)) fail("Interface path");
        if(_strnicmp(detail->DevicePath,"\\\\?\\usb#vid_05a9&pid_a518&mi_00#",32)) continue;
        SetupDiDestroyDeviceInfoList(devices);
        device=CreateFileA(detail->DevicePath,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,NULL);
        if(device==INVALID_HANDLE_VALUE) fail("Open camera");
        if(!WinUsb_Initialize(device,&usb)) fail("Initialize WinUSB");
        break;
    }
}
struct gspca_dev { struct {int width,height;} pixfmt; int mode; };
struct sd { struct gspca_dev gspca_dev; int sensor,sif,revision,bridge,clockdiv,sensor_width,sensor_height; };
static int packet_size;
#define ARRAY_SIZE(x) (sizeof(x)/sizeof(*(x)))
#define msleep Sleep
#define gspca_dbg(dev,level,...) do { if ((level)==1) fprintf(stderr,__VA_ARGS__); } while(0)
#define D_PROBE 1
#define D_USBI 0
#define D_USBO 0
#define gspca_err(dev,...) fprintf(stderr,__VA_ARGS__)
#define pr_warn(...) fprintf(stderr,__VA_ARGS__)
static int reg_io(int reg, int value, int size, int read) {
    WINUSB_SETUP_PACKET setup={(UCHAR)(read?0xc0:0x40),1,0,(USHORT)reg,(USHORT)size};
    unsigned char data[8]={0};
    memcpy(data,&value,sizeof(value));
    ULONG actual=0;
    LARGE_INTEGER start,now,hz;
    QueryPerformanceFrequency(&hz);
    QueryPerformanceCounter(&start);
    do { QueryPerformanceCounter(&now); } while((now.QuadPart-start.QuadPart)*1000000 < hz.QuadPart*150);
    if(!WinUsb_ControlTransfer(usb,setup,data,size,&actual,NULL) || actual!=(ULONG)size) fail("OV518 register transfer");
    return data[0];
}
static void reg_w(struct sd *sd,int reg,int val){ reg_io(reg,val,1,0); }
static int reg_r(struct sd *sd,int reg){ return reg_io(reg,0,1,1); }
static int reg_r8(struct sd *sd,int reg){ return reg_io(reg,0,8,1); }
static void ov518_reg_w32(struct sd *sd,int reg,int val,int n){ reg_io(reg,val,n,0); }
#include "ov518-driver.h"
static void init_sensor(struct sd *sd) {
    sd->sensor=-1;
    ov518_configure(&sd->gspca_dev);
    if(!init_ov_sensor(sd,OV7xx0_SID)) ov7xx0_configure(sd);
    else if(!init_ov_sensor(sd,OV6xx0_SID)) ov6xx0_configure(sd);
    else { fprintf(stderr,"Unrecognized sensor address\n"); SetLastError(ERROR_NOT_SUPPORTED); fail("Detect image sensor"); }
    switch(sd->sensor) {
#define LOAD(table) write_i2c_regvals(sd,table,ARRAY_SIZE(table))
    case SEN_OV6630: case SEN_OV66308AF: LOAD(norm_6x30); break;
    case SEN_OV6620: LOAD(norm_6x20); break;
    case SEN_OV7620: case SEN_OV7620AE: LOAD(norm_7620); break;
    case SEN_OV7640: case SEN_OV7648: LOAD(norm_7640); break;
    case SEN_OV7610: case SEN_OV76BE: LOAD(norm_7610); i2c_w_mask(sd,0x0e,0,0x40); break;
    default: fprintf(stderr,"Unsupported sensor %d\n",sd->sensor); SetLastError(ERROR_NOT_SUPPORTED); fail("Detect image sensor");
    }
}

#include "ov518-decoder.h"
#pragma comment(lib,"gdi32")
#pragma comment(lib,"user32")
enum { WIDTH=320, HEIGHT=240, PIXELS=WIDTH*HEIGHT, QUEUE=4, PACKETS=32, CAPACITY=PIXELS*3 };
static unsigned char compressed[CAPACITY+32], yuv[PIXELS*3/2], bgra[PIXELS*4];
static HWND window;
static int running=1,frames,changes;
static unsigned min_y=255,max_y,last_hash;
static LRESULT CALLBACK window_proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_DESTROY){running=0;return 0;}
    if(msg==WM_PAINT){
        PAINTSTRUCT ps;
        HDC dc=BeginPaint(hwnd,&ps);
        BITMAPINFO info={0};
        info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=WIDTH; info.bmiHeader.biHeight=-HEIGHT;
        info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32;
        RECT rect;
        GetClientRect(hwnd,&rect);
        StretchDIBits(dc,0,0,rect.right,rect.bottom,0,0,WIDTH,HEIGHT,bgra,&info,DIB_RGB_COLORS,SRCCOPY);
        EndPaint(hwnd,&ps);
        return 0;
    }
    return DefWindowProcA(hwnd,msg,wp,lp);
}
static unsigned char clamp8(int x){return (unsigned char)max(0,min(255,x));}
static void display_frame(int length) {
    if(length<80 || (length&7)) return;
    memset(compressed+length,0,32);
    if(v4lconvert_ov518_to_yuv420(compressed,yuv,WIDTH,HEIGHT,0,length)) return;
    unsigned hash=2166136261u;
    for(int i=0;i<PIXELS;i++){
        int chroma=(i/WIDTH/2)*(WIDTH/2)+(i%WIDTH)/2;
        int y=yuv[i],u=yuv[PIXELS+chroma]-128,v=yuv[PIXELS*5/4+chroma]-128;
        bgra[4*i]=clamp8(y+((454*u)>>8));
        bgra[4*i+1]=clamp8(y-((88*u+183*v)>>8));
        bgra[4*i+2]=clamp8(y+((359*v)>>8));
        hash=(hash^y)*16777619u;
        min_y=min(min_y,(unsigned)y); max_y=max(max_y,(unsigned)y);
    }
    changes+=frames && hash!=last_hash;
    last_hash=hash;
    frames++;
    if(window){
        InvalidateRect(window,NULL,FALSE);
        UpdateWindow(window);
        if(frames==1 || frames%30==0){
            char title[100];
            sprintf_s(title,sizeof(title),"TwinkleCam Pro | 320 x 240 | Frame %d",frames);
            SetWindowTextA(window,title);
        }
    }
}
static int synced,used;
static unsigned char sequence;
static void handle_packet(unsigned char *p,ULONG n) {
    if(n>=8 && !(p[0]|p[1]|p[2]|p[3]|p[5]) && p[6]){
        if(synced) display_frame(used);
        synced=1;used=0;sequence=0;
    }
    if(!synced) return;
    if(n&7){
        unsigned char nr=p[--n];
        if(nr==sequence)sequence++;
        else if(nr || !sequence){synced=0;return;}
    }
    if((n&7) || n>CAPACITY-(ULONG)used){synced=0;return;}
    memcpy(compressed+used,p,n); used+=n;
}
struct slot {
    unsigned char *data;
    WINUSB_ISOCH_BUFFER_HANDLE buffer;
    OVERLAPPED ov;
    USBD_ISO_PACKET_DESCRIPTOR packets[PACKETS];
};
static struct slot slots[QUEUE];
static int submit(struct slot *s,int continuous) {
    ResetEvent(s->ov.hEvent);
    memset(s->packets,0,sizeof(s->packets));
    return WinUsb_ReadIsochPipeAsap(s->buffer,0,packet_size*PACKETS,(UCHAR)continuous,PACKETS,s->packets,&s->ov)
        || GetLastError()==ERROR_IO_PENDING;
}
static UCHAR select_pipe(void) {
    int selected=-1;
    UCHAR pipe=0;
    USB_INTERFACE_DESCRIPTOR desc;
    for(int alt=0;alt<256 && WinUsb_QueryInterfaceSettings(usb,(UCHAR)alt,&desc);alt++) {
        for(UCHAR ep=0;ep<desc.bNumEndpoints;ep++){
            WINUSB_PIPE_INFORMATION_EX info;
            if(!WinUsb_QueryPipeEx(usb,(UCHAR)alt,ep,&info))fail("Query pipe");
            if(info.PipeType==UsbdPipeTypeIsochronous && (info.PipeId&0x80) && info.MaximumBytesPerInterval>(ULONG)packet_size) {
                selected=desc.bAlternateSetting;packet_size=info.MaximumBytesPerInterval;pipe=info.PipeId;
            }
        }
    }
    if(selected<0 || !WinUsb_SetCurrentAlternateSetting(usb,(UCHAR)selected)) fail("Select streaming interface");
    fprintf(stderr,"Alternate %d, endpoint 0x%02x, %d bytes/interval\n",selected,pipe,packet_size);
    return pipe;
}
static struct sd sd;
static UCHAR capture_pipe;
static int next_slot;
static volatile LONG busy;

void twinkle_close(void) {
    capture_error=NULL;
    if(usb && capture_pipe)WinUsb_AbortPipe(usb,capture_pipe);
    for(int i=0;i<QUEUE;i++){
        struct slot *s=&slots[i];
        if(s->buffer){
            ULONG ignored;
            WinUsb_GetOverlappedResult(usb,&s->ov,&ignored,TRUE);
            WinUsb_UnregisterIsochBuffer(s->buffer);
        }
        if(s->ov.hEvent)CloseHandle(s->ov.hEvent);
        free(s->data);
    }
    memset(slots,0,sizeof(slots));
    if(usb && capture_pipe){
        jmp_buf guard;
        capture_error=&guard;
        if(!setjmp(guard)){
            reg_w_mask(&sd,R51x_SYS_RESET,0x3a,0x3a);
            reg_w_mask(&sd,R518_GPIO_OUT,0,2);
        }
        capture_error=NULL;
        WinUsb_SetCurrentAlternateSetting(usb,0);
    }
    if(usb)WinUsb_Free(usb);
    if(device && device!=INVALID_HANDLE_VALUE)CloseHandle(device);
    usb=NULL;device=NULL;capture_pipe=0;
    InterlockedExchange(&busy,0);
}
DWORD twinkle_open(void) {
    if(InterlockedCompareExchange(&busy,1,0))return ERROR_BUSY;
    jmp_buf guard;
    capture_error=&guard;
    if(setjmp(guard)){
        DWORD err=capture_status;
        twinkle_close();
        return err;
    }
    memset(&sd,0,sizeof(sd));
    packet_size=next_slot=frames=changes=synced=used=0;
    min_y=255;max_y=0;
    sd.bridge=BRIDGE_OV518PLUS;
    open_camera();
    init_sensor(&sd);
    capture_pipe=select_pipe();
    sd.sensor_width=sd.gspca_dev.pixfmt.width=WIDTH;
    sd.sensor_height=sd.gspca_dev.pixfmt.height=HEIGHT;
    sd.gspca_dev.mode=sd.sif?2:1;
    ov518_mode_init_regs(&sd);set_ov_sensor_window(&sd);
    reg_w(&sd,R51x_SYS_SNAP,2);reg_w(&sd,R51x_SYS_SNAP,1);
    reg_w(&sd,0x2f,0x80);reg_w(&sd,R51x_SYS_RESET,0);reg_w_mask(&sd,R518_GPIO_OUT,2,2);
    for(int i=0;i<QUEUE;i++){
        struct slot *s=&slots[i];
        s->data=calloc(PACKETS,packet_size);s->ov.hEvent=CreateEvent(NULL,TRUE,FALSE,NULL);
        if(!s->data || !s->ov.hEvent || !WinUsb_RegisterIsochBuffer(usb,capture_pipe,s->data,PACKETS*packet_size,&s->buffer))fail("Register USB buffers");
        if(!submit(s,i!=0))fail("Queue video read");
    }
    capture_error=NULL;
    return ERROR_SUCCESS;
}
// One capture worker owns the camera until close. YUY2 is top-down.
DWORD twinkle_next(unsigned char *out) {
    jmp_buf guard;
    capture_error=&guard;
    if(setjmp(guard)){capture_error=NULL;return capture_status;}
    int initial=frames;
    ULONGLONG deadline=GetTickCount64()+3000;
    while(frames==initial){
        if(GetTickCount64()>=deadline){capture_error=NULL;return ERROR_TIMEOUT;}
        struct slot *s=&slots[next_slot];
        ULONG actual;
        if(WaitForSingleObject(s->ov.hEvent,2000)!=WAIT_OBJECT_0 || !WinUsb_GetOverlappedResult(usb,&s->ov,&actual,FALSE))fail("Receive video");
        for(int p=0;p<PACKETS;p++){
            USBD_ISO_PACKET_DESCRIPTOR d=s->packets[p];
            if(d.Status || d.Offset>(ULONG)(PACKETS*packet_size) || d.Length>(ULONG)(PACKETS*packet_size)-d.Offset){synced=0;continue;}
            if(d.Length)handle_packet(s->data+d.Offset,d.Length);
        }
        if(!submit(s,TRUE) && !submit(s,FALSE))fail("Requeue video read");

        next_slot=(next_slot+1)%QUEUE;
    }
    if(out){
        for(int i=0;i<PIXELS;i+=2){
            int uv=(i/WIDTH/2)*(WIDTH/2)+(i%WIDTH)/2;
            *out++=yuv[i]; *out++=yuv[PIXELS+uv];
            *out++=yuv[i+1]; *out++=yuv[PIXELS*5/4+uv];
        }
    }
    capture_error=NULL;
    return ERROR_SUCCESS;
}
#ifndef TWINKLE_SOURCE
int main(int argc,char **argv){
    int test=argc>1 && strcmp(argv[1],"--test")==0;
    DWORD status=twinkle_open();
    if(status){
        fprintf(stderr,"Camera open error %lu\n",status);
        if(!test){
            char message[240];
            sprintf_s(message,sizeof(message),"Could not open the TwinkleCam (Windows error %lu). Check the USB connection, finish WinUSB setup, and close other apps using the camera.",status);
            MessageBoxA(NULL,message,"TwinkleCam Pro",MB_OK|MB_ICONERROR);
        }
        return 1;
    }
    if(!test){
        WNDCLASSA wc={0};
        wc.lpfnWndProc=window_proc;wc.hInstance=GetModuleHandleA(NULL);wc.lpszClassName="TwinklePreview";wc.hCursor=LoadCursor(NULL,IDC_ARROW);
        if(!RegisterClassA(&wc))fail("Register window");
        window=CreateWindowA(wc.lpszClassName,"TwinkleCam Pro",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,656,519,NULL,NULL,wc.hInstance,NULL);
        if(!window)fail("Create preview");
    }
    ULONGLONG start=GetTickCount64();
    while(running){
        MSG msg;
        while(PeekMessage(&msg,NULL,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessage(&msg);}
        if(!running || (test && GetTickCount64()-start>=5000))break;
        status=twinkle_next(NULL);
        if(status)break;
    }
    twinkle_close();
    fprintf(stderr,"%d decoded frames, %d changed, luma %u..%u\n",frames,changes,min_y,max_y);
    return status || (test && (!changes || max_y==min_y));
}
#endif
DWORD twinkle_nv12(unsigned char *dst){
    DWORD err=twinkle_next(NULL);
    if(err)return err;
    memcpy(dst,yuv,PIXELS);
    for(int i=0;i<PIXELS/4;i++){
        dst[PIXELS+2*i]=yuv[PIXELS+i];
        dst[PIXELS+2*i+1]=yuv[PIXELS+PIXELS/4+i];
    }
    return ERROR_SUCCESS;
}
