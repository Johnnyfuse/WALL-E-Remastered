// Probe x86 Vulkan before launching the game. Some DXVK/driver failures
// terminate the caller instead of returning a null API or an HRESULT.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <string>
#include <cwchar>
static const std::wstring& modRoot(){
    static const std::wstring root=[](){
        wchar_t path[MAX_PATH]={};
        DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
        if(!n||n>=MAX_PATH)ExitProcess(2);
        std::wstring p(path);
        return p.substr(0,p.find_last_of(L"\\")+1);
    }();
    return root;
}
static void report(const char*,...){}
#include "vulkan.hpp"

int WINAPI WinMain(HINSTANCE,HINSTANCE,LPSTR,int){
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
    auto* api=tryVulkan(D3D_SDK_VERSION);
    if(!api)return 3;
    HWND window=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!window){api->Release();return 4;}
    D3DPRESENT_PARAMETERS p={};
    p.BackBufferWidth=64;p.BackBufferHeight=64;p.BackBufferFormat=D3DFMT_X8R8G8B8;
    p.SwapEffect=D3DSWAPEFFECT_DISCARD;p.hDeviceWindow=window;p.Windowed=TRUE;
    p.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    IDirect3DDevice9* device=nullptr;
    HRESULT hr=api->CreateDevice(0,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING,&p,&device);
    if(device){
        hr=device->Clear(0,nullptr,D3DCLEAR_TARGET,0xff000000,1.f,0);
        if(SUCCEEDED(hr))hr=device->Present(nullptr,nullptr,nullptr,nullptr);
        device->Release();
    }
    api->Release();
    DestroyWindow(window);
    return SUCCEEDED(hr)&&device?0:5;
}
