#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d9.h>
#include <cstdio>
#include <cstdarg>
#include <cwchar>
#include "logpath.inc"
static void report(const char* fmt,...){
    FILE* f=nullptr;
    if(_wfopen_s(&f,REPORT_PATH,L"ab")!=0 || !f) return;
    va_list ap;va_start(ap,fmt);vfprintf(f,fmt,ap);va_end(ap);
    fputc('\n',f);fclose(f);
}
using Device=IDirect3DDevice9;
// Immutable per-session snapshot created by the launch worker under its lock.
struct Preferences {
    float pbr=1,shadows=1,relief=1,lamps=1,volume=1,ssr=1;
    UINT frameLimit=120;
    UINT textureScale=2,shadowTier=1,materialTier=1,aoTier=1;
    bool hd=true,temporal=true,bounce=true,ao=true;
    void read(){
        frameLimit=GetPrivateProfileIntW(L"Graphics",L"FrameLimit",120,PREF_PATH);
        if(frameLimit&&(frameLimit<30||frameLimit>240))frameLimit=120;
        report("FrameLimit=%u",frameLimit);
        auto pct=[](const wchar_t* key){
            UINT v=GetPrivateProfileIntW(L"Graphics",key,100,PREF_PATH);
            return v<=150?float(v)/100.f:1.f;
        };
        shadowTier=GetPrivateProfileIntW(L"Graphics",L"ShadowTier",1,PREF_PATH);
        if(shadowTier>2)shadowTier=1;
        materialTier=GetPrivateProfileIntW(L"Graphics",L"MaterialTier",1,PREF_PATH);
        if(materialTier>2)materialTier=1;
        aoTier=GetPrivateProfileIntW(L"Graphics",L"AOTier",1,PREF_PATH);
        if(aoTier>2)aoTier=1;
        hd=GetPrivateProfileIntW(L"Graphics",L"HD",1,PREF_PATH)==1;
        textureScale=GetPrivateProfileIntW(L"Graphics",L"TextureScale",2,PREF_PATH);
        if(textureScale<1||textureScale>4)textureScale=2;
        hd=hd&&textureScale>1;
        report("HD enabled=%d scale=%u",hd,textureScale);
        pbr=pct(L"PBR");shadows=pct(L"Shadows");relief=pct(L"Relief");lamps=pct(L"Lamps");
        volume=pct(L"Volume");ssr=pct(L"SSR");
        temporal=GetPrivateProfileIntW(L"Graphics",L"Temporal",1,PREF_PATH)==1;
        bounce=GetPrivateProfileIntW(L"Graphics",L"Bounce",1,PREF_PATH)==1;
        ao=GetPrivateProfileIntW(L"Graphics",L"AO",1,PREF_PATH)==1;
        report("PBR %.2f | 4131 material maps, 272 neutral resources",pbr);
        report("Graphics shadows=%.2f relief=%.2f lamps=%.2f volume=%.2f SSR=%.2f temporal=%d bounce=%d AO=%d",
            shadows,relief,lamps,volume,ssr,temporal,bounce,ao);
    }
};
static Preferences prefs;
#include "framelimit.hpp"
#include "framestats.hpp"
#include "pass.hpp"
#include "decal.hpp"
struct GraphicsDevice final:IDirect3DDevice9 {
    Device* dev; ShadowPass fx; Badges badges; LONG refs=1;
    FrameLimit limiter;
    FrameStats stats;
    explicit GraphicsDevice(Device* d):dev(d),fx(d),limiter(prefs.frameLimit){}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        if(!out) return E_POINTER;
        if(id==__uuidof(IUnknown)||id==__uuidof(IDirect3DDevice9)){AddRef();*out=this;return S_OK;}
        return dev->QueryInterface(id,out);
    }
    ULONG STDMETHODCALLTYPE AddRef() override {return InterlockedIncrement(&refs);}
    ULONG STDMETHODCALLTYPE Release() override {
        LONG n=InterlockedDecrement(&refs);
        if(!n){Device* original=dev;delete this;original->Release();}
        return n;
    }
    #include "device.inc"
};
struct GraphicsApi final:IDirect3D9 {
    IDirect3D9* dev; LONG refs=1;
    explicit GraphicsApi(IDirect3D9* d):dev(d){}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        if(!out) return E_POINTER;
        if(id==__uuidof(IUnknown)||id==__uuidof(IDirect3D9)){AddRef();*out=this;return S_OK;}
        return dev->QueryInterface(id,out);
    }
    ULONG STDMETHODCALLTYPE AddRef() override {return InterlockedIncrement(&refs);}
    ULONG STDMETHODCALLTYPE Release() override {
        LONG n=InterlockedDecrement(&refs);if(!n){dev->Release();delete this;}return n;
    }
    HRESULT STDMETHODCALLTYPE CreateDevice(UINT adapter,D3DDEVTYPE type,HWND window,DWORD flags,D3DPRESENT_PARAMETERS* pp,Device** out) override {
        HRESULT hr=dev->CreateDevice(adapter,type,window,flags,pp,out);
        if(SUCCEEDED(hr)&&out&&*out){
            report("Device created: %ux%u fmt=%d ms=%d flags=%08x",pp->BackBufferWidth,pp->BackBufferHeight,pp->BackBufferFormat,pp->MultiSampleType,flags);
            *out=new GraphicsDevice(*out);
        }
        return hr;
    }
    #include "api.inc"
};
#include "vulkan.hpp"
extern "C" IDirect3D9* WINAPI Direct3DCreate9(UINT version){
    wchar_t title[MAX_PATH]={};
    DWORD n=GetModuleFileNameW(nullptr,title,MAX_PATH);
    auto* name=n&&n<MAX_PATH?wcsrchr(title,L'\\'):nullptr;
    bool game=name&&!_wcsicmp(name+1,L"WALL-E.exe");
    if(game){
        report("WALL-E renderer PID=%lu",GetCurrentProcessId());
        prefs.read();
        bool vk=GetPrivateProfileIntW(L"Graphics",L"Vulkan",0,PREF_PATH)==1;
        if(vk){
            if(auto* api=tryVulkan(version))return new GraphicsApi(api);
        }
        bool rejected=!vk&&GetPrivateProfileIntW(L"Graphics",L"VulkanRequested",0,PREF_PATH)==1;
        if(rejected)report("DXVK unavailable: launcher preflight failed");
        report("Backend=Direct3D9 fallback=%d",int(vk||rejected));
    }
    static HMODULE systemRuntime=[](){
        wchar_t sys[MAX_PATH]={};
        UINT n=GetSystemDirectoryW(sys,MAX_PATH);
        if(!n||n>MAX_PATH-12)return HMODULE(nullptr);
        wcscat_s(sys,L"\\d3d9.dll");
        return LoadLibraryExW(sys,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    }();
    if(!systemRuntime)return nullptr;
    auto create=reinterpret_cast<decltype(&Direct3DCreate9)>(GetProcAddress(systemRuntime,"Direct3DCreate9"));
    if(!create||create==&Direct3DCreate9)return nullptr;
    auto* real=create(version);
    if(!real||!game)return real;
    return new GraphicsApi(real);
}
