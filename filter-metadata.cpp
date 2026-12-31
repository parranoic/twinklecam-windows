#include <windows.h>
#include <dshow.h>
#include <ks.h>
#include <ksmedia.h>
#include <stdio.h>
struct __declspec(uuid("97f7c4d4-547b-4a5f-8332-536430ad2e4d")) FilterData : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Parse(BYTE*,ULONG,BYTE**)=0;
    virtual HRESULT STDMETHODCALLTYPE Create(REGFILTER2*,BYTE**,ULONG*)=0;
};
int main(){
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 1;
    FilterData *mapper=nullptr;
    HRESULT hr=CoCreateInstance(CLSID_FilterMapper2,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&mapper));
    if(FAILED(hr))return 1;
    REGPINTYPES type={&MEDIATYPE_Video,&MEDIASUBTYPE_YUY2};
    REGFILTERPINS2 pin={REG_PINFLAG_B_OUTPUT,1,1,&type,0,nullptr,&PIN_CATEGORY_CAPTURE};
    REGFILTER2 reg={};reg.dwVersion=2;reg.dwMerit=MERIT_DO_NOT_USE;reg.cPins2=1;reg.rgPins2=&pin;
    BYTE *data=nullptr;ULONG size=0;hr=mapper->Create(&reg,&data,&size);
    if(SUCCEEDED(hr)){FILE *f=nullptr;if(fopen_s(&f,"twinkle-filter.bin","wb"))return 1;fwrite(data,1,size,f);fclose(f);}
    CoTaskMemFree(data);mapper->Release();CoUninitialize();return FAILED(hr);
}
