#include <streams.h>
#include <ks.h>
#include <ksmedia.h>
#include <new>
extern "C" DWORD twinkle_open(void);
extern "C" DWORD twinkle_next(unsigned char *);
extern "C" void twinkle_close(void);
static const CLSID camera_id={0xa2d661ae,0xc058,0x4f90,{0x90,0xa9,0x54,0x33,0x54,0x7d,0x43,0x30}};
static constexpr LONG width=320,height=240,bytes=width*height*2;
static constexpr REFERENCE_TIME interval=333333;
class CapturePin final : public CSourceStream, public IAMStreamConfig, public IKsPropertySet {
    bool opened=false;
    ULONGLONG origin=0;
    REFERENCE_TIME last=0;
public:
    CapturePin(CSource *owner,HRESULT *hr): CSourceStream(L"Video",hr,owner,L"Capture") {}
    DECLARE_IUNKNOWN;
    STDMETHODIMP NonDelegatingQueryInterface(REFIID id,void **p) override {
        if(id==IID_IAMStreamConfig)return GetInterface(static_cast<IAMStreamConfig*>(this),p);
        if(id==IID_IKsPropertySet)return GetInterface(static_cast<IKsPropertySet*>(this),p);
        return CSourceStream::NonDelegatingQueryInterface(id,p);
    }
    HRESULT GetMediaType(CMediaType *mt) override {
        mt->InitMediaType();
        mt->SetType(&MEDIATYPE_Video);mt->SetSubtype(&MEDIASUBTYPE_YUY2);
        mt->SetFormatType(&FORMAT_VideoInfo);mt->SetSampleSize(bytes);
        auto *v=reinterpret_cast<VIDEOINFOHEADER*>(mt->AllocFormatBuffer(sizeof(VIDEOINFOHEADER)));
        if(!v)return E_OUTOFMEMORY;
        ZeroMemory(v,sizeof(*v));v->AvgTimePerFrame=interval;v->dwBitRate=bytes*8*30;
        v->bmiHeader.biSize=sizeof(BITMAPINFOHEADER);v->bmiHeader.biPlanes=1;
        v->bmiHeader.biWidth=width;v->bmiHeader.biHeight=height;v->bmiHeader.biBitCount=16;
        v->bmiHeader.biCompression=MAKEFOURCC('Y','U','Y','2');v->bmiHeader.biSizeImage=bytes;
        return S_OK;
    }
    HRESULT CheckMediaType(const CMediaType *m) override {
        if(*m->Type()!=MEDIATYPE_Video || *m->Subtype()!=MEDIASUBTYPE_YUY2 || *m->FormatType()!=FORMAT_VideoInfo || m->FormatLength()<sizeof(VIDEOINFOHEADER))return VFW_E_TYPE_NOT_ACCEPTED;
        auto *v=reinterpret_cast<const VIDEOINFOHEADER*>(m->Format());
        return v && v->bmiHeader.biWidth==width && v->bmiHeader.biHeight==height && v->bmiHeader.biBitCount==16 && v->bmiHeader.biCompression==MAKEFOURCC('Y','U','Y','2') ? S_OK:VFW_E_TYPE_NOT_ACCEPTED;
    }
    HRESULT DecideBufferSize(IMemAllocator *alloc,ALLOCATOR_PROPERTIES *p) override {
        p->cBuffers=max(p->cBuffers,3);p->cbBuffer=max(p->cbBuffer,bytes);p->cbAlign=max(p->cbAlign,1);
        ALLOCATOR_PROPERTIES got={};
        HRESULT hr=alloc->SetProperties(p,&got);
        return FAILED(hr)?hr:(got.cbBuffer>=bytes?S_OK:E_FAIL);
    }
    HRESULT OnThreadCreate() override {
        DWORD err=twinkle_open();
        opened=err==ERROR_SUCCESS;origin=GetTickCount64();last=0;
        return HRESULT_FROM_WIN32(err);
    }
    HRESULT OnThreadDestroy() override {if(opened)twinkle_close();opened=false;return S_OK;}
    HRESULT FillBuffer(IMediaSample *sample) override {
        BYTE *out=nullptr;
        HRESULT hr=sample->GetPointer(&out);
        if(FAILED(hr))return hr;
        if(sample->GetSize()<bytes)return E_FAIL;
        DWORD err=twinkle_next(out);
        if(err)return HRESULT_FROM_WIN32(err);
        REFERENCE_TIME begin=(GetTickCount64()-origin)*10000;
        begin=max(begin,last+1);last=begin;
        REFERENCE_TIME end=begin+interval;
        sample->SetTime(&begin,&end);sample->SetSyncPoint(TRUE);
        return sample->SetActualDataLength(bytes);
    }
    STDMETHODIMP GetFormat(AM_MEDIA_TYPE **out) override {
        if(!out)return E_POINTER;
        CMediaType mt;HRESULT hr=GetMediaType(&mt);
        if(FAILED(hr))return hr;
        *out=CreateMediaType(&mt);return *out?S_OK:E_OUTOFMEMORY;
    }
    STDMETHODIMP SetFormat(AM_MEDIA_TYPE *type) override {
        if(!type)return E_POINTER;
        CMediaType m(*type);return CheckMediaType(&m);
    }
    STDMETHODIMP GetNumberOfCapabilities(int *count,int *size) override {
        if(!count||!size)return E_POINTER;*count=1;*size=sizeof(VIDEO_STREAM_CONFIG_CAPS);return S_OK;
    }
    STDMETHODIMP GetStreamCaps(int i,AM_MEDIA_TYPE **type,BYTE *buf) override {
        if(!type||!buf)return E_POINTER;if(i!=0)return S_FALSE;
        auto *c=reinterpret_cast<VIDEO_STREAM_CONFIG_CAPS*>(buf);ZeroMemory(c,sizeof(*c));
        c->guid=FORMAT_VideoInfo;c->InputSize=c->MinOutputSize=c->MaxOutputSize=c->MinCroppingSize=c->MaxCroppingSize={width,height};
        c->MinFrameInterval=c->MaxFrameInterval=interval;c->MinBitsPerSecond=c->MaxBitsPerSecond=bytes*8*30;
        return GetFormat(type);
    }
    STDMETHODIMP Set(REFGUID,DWORD,LPVOID,DWORD,LPVOID,DWORD) override {return E_NOTIMPL;}
    STDMETHODIMP QuerySupported(REFGUID set,DWORD id,DWORD *flags) override {
        if(set!=AMPROPSETID_Pin)return E_PROP_SET_UNSUPPORTED;
        if(id!=AMPROPERTY_PIN_CATEGORY)return E_PROP_ID_UNSUPPORTED;
        if(flags)*flags=KSPROPERTY_SUPPORT_GET;return S_OK;
    }
    STDMETHODIMP Get(REFGUID set,DWORD id,LPVOID,DWORD,LPVOID out,DWORD len,DWORD *written) override {
        HRESULT hr=QuerySupported(set,id,nullptr);if(FAILED(hr))return hr;
        if(written)*written=sizeof(GUID);
        if(!out)return written?S_OK:E_POINTER;
        if(len<sizeof(GUID))return HRESULT_FROM_WIN32(ERROR_MORE_DATA);
        *static_cast<GUID*>(out)=PIN_CATEGORY_CAPTURE;return S_OK;
    }
};
class Camera final : public CSource {
public:
    Camera(LPUNKNOWN outer,HRESULT *hr):CSource(L"TwinkleCam Pro",outer,camera_id,hr){
        if(!new(std::nothrow) CapturePin(this,hr))*hr=E_OUTOFMEMORY;
    }
    static CUnknown * WINAPI create(LPUNKNOWN outer,HRESULT *hr){
        return new(std::nothrow) Camera(outer,hr);
    }
};
CFactoryTemplate g_Templates[]={{L"TwinkleCam Pro",&camera_id,Camera::create,nullptr,nullptr}};
int g_cTemplates=1;
extern "C" BOOL WINAPI DllEntryPoint(HINSTANCE,ULONG,LPVOID);
BOOL WINAPI DllMain(HINSTANCE dll,DWORD reason,LPVOID arg){return DllEntryPoint(dll,reason,arg);}
