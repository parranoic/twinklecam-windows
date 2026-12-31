#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfvirtualcamera.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <stdio.h>
#include "mf-id.h"
using Microsoft::WRL::ComPtr;
#define TRY(expr) do { HRESULT hr=(expr); if(FAILED(hr)){fwprintf(stderr,L"Line %d: 0x%08lx\n",__LINE__,hr);return hr;} } while(0)
static HRESULT test() {
    ComPtr<IMFAttributes> attrs;
    TRY(MFCreateAttributes(&attrs,1));
    TRY(attrs->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID));
    IMFActivate **devices=nullptr;UINT32 n=0;
    TRY(MFEnumDeviceSources(attrs.Get(),&devices,&n));
    ComPtr<IMFActivate> camera;
    for(UINT32 i=0;i<n;++i){
        WCHAR name[256]={};
        if(SUCCEEDED(devices[i]->GetString(MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME,name,256,nullptr)) && wcsstr(name,TWINKLE_NAME)){
            wprintf(L"%ls\n",name);camera=devices[i];
        }
        devices[i]->Release();
    }
    CoTaskMemFree(devices);
    if(!camera)return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    ComPtr<IMFMediaSource> source;TRY(camera->ActivateObject(IID_PPV_ARGS(&source)));
    ComPtr<IMFSourceReader> reader;TRY(MFCreateSourceReaderFromMediaSource(source.Get(),nullptr,&reader));
    unsigned changes=0,previous=0,count=0;
    for(int tries=0;tries<90 && count<30;tries++){
        ComPtr<IMFSample> sample; DWORD flags=0;
        TRY(reader->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM,0,nullptr,&flags,nullptr,&sample));
        if(flags&(MF_SOURCE_READERF_ERROR|MF_SOURCE_READERF_ENDOFSTREAM))return E_FAIL;
        if(!sample)continue;
        ComPtr<IMFMediaBuffer> buf;TRY(sample->ConvertToContiguousBuffer(&buf));
        BYTE *p; DWORD length;TRY(buf->Lock(&p,nullptr,&length));
        unsigned h=2166136261u;for(DWORD j=0;j<length;j++)h=(h^p[j])*16777619u;
        buf->Unlock();if(length!=320*240*3/2)return E_UNEXPECTED;
        changes+=(count && previous!=h);previous=h;++count;
    }
    reader.Reset();camera->ShutdownObject();
    wprintf(L"%u native NV12 frames, %u changed\n",count,changes);
    return count==30 && changes?S_OK:E_FAIL;
}
int wmain(int argc,wchar_t **argv){
    HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if(FAILED(hr))return 1;
    hr=MFStartup(MF_VERSION);
    if(SUCCEEDED(hr)){
        if(argc==2 && !wcscmp(argv[1],L"test"))hr=test();
        else if(argc==2 && (!wcscmp(argv[1],L"start") || !wcscmp(argv[1],L"remove"))){
            ComPtr<IMFVirtualCamera> cam;
            hr=MFCreateVirtualCamera(MFVirtualCameraType_SoftwareCameraSource,MFVirtualCameraLifetime_System,MFVirtualCameraAccess_CurrentUser,TWINKLE_NAME,TWINKLE_MF_ID,nullptr,0,&cam);
            if(SUCCEEDED(hr))hr=!wcscmp(argv[1],L"start")?cam->Start(nullptr):cam->Remove();
        } else hr=E_INVALIDARG;
        MFShutdown();
    }
    CoUninitialize();wprintf(L"Result 0x%08lx\n",hr);return FAILED(hr);
}
