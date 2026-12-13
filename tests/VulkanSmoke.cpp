// Build for x86 in a scratch folder. Never replace the game executable.
// Load the same proxy as a session, draw a triangle and verify pixels across Reset.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <cstdio>
#include <cstring>
#pragma comment(lib, "user32.lib")
#define CHECK(x) do{ HRESULT hr=(x); if(FAILED(hr)){printf("%s: %08lx\n",#x,hr);return 1;} }while(0)
int main(int argc,char** argv){
    if(argc!=2)return 2;
    bool expectVk=!strcmp(argv[1],"vulkan");
    HWND window=CreateWindowW(L"STATIC",L"Renderer QA",WS_POPUP,0,0,640,360,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!window)return 3;
    HMODULE proxy=LoadLibraryW(L".\\d3d9.dll");
    if(!proxy)return 4;
    auto create=reinterpret_cast<decltype(&Direct3DCreate9)>(GetProcAddress(proxy,"Direct3DCreate9"));
    auto* api=create?create(D3D_SDK_VERSION):nullptr;
    if(!api)return 5;
    D3DADAPTER_IDENTIFIER9 gpu={};
    CHECK(api->GetAdapterIdentifier(0,0,&gpu));
    bool vk=GetModuleHandleW(L"DXVK32.dll")!=nullptr;
    printf("DXVK=%d VulkanLoader=%d GPU=%s\n",int(vk),int(GetModuleHandleW(L"vulkan-1.dll")!=nullptr),gpu.Description);
    if(vk!=expectVk||(vk&&!GetModuleHandleW(L"vulkan-1.dll")))return 6;
    D3DPRESENT_PARAMETERS p={};
    p.BackBufferWidth=640;p.BackBufferHeight=360;p.BackBufferFormat=D3DFMT_X8R8G8B8;
    p.SwapEffect=D3DSWAPEFFECT_DISCARD;p.hDeviceWindow=window;p.Windowed=TRUE;
    p.EnableAutoDepthStencil=TRUE;p.AutoDepthStencilFormat=D3DFMT_D24S8;
    p.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    IDirect3DDevice9* d=nullptr;
    CHECK(api->CreateDevice(0,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING|D3DCREATE_MULTITHREADED,&p,&d));
    for(int frame=0;frame<4;++frame){
        if(frame==2){p.BackBufferWidth=512;p.BackBufferHeight=320;CHECK(d->Reset(&p));}
        const DWORD c=frame%2?0xffe89533:0xff68bbc4;
        struct Vertex {float x,y,z,w;DWORD color;};
        Vertex v[]={{80,40,0.5f,1,c},{400,40,0.5f,1,c},{240,280,0.5f,1,c}};
        CHECK(d->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0xff183042,1.f,0));
        CHECK(d->BeginScene());
        CHECK(d->SetRenderState(D3DRS_LIGHTING,FALSE));
        CHECK(d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE));
        CHECK(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE));
        CHECK(d->DrawPrimitiveUP(D3DPT_TRIANGLELIST,1,v,sizeof(Vertex)));
        CHECK(d->EndScene());
        IDirect3DSurface9 *rt=nullptr,*cpu=nullptr;
        CHECK(d->GetRenderTarget(0,&rt));
        CHECK(d->CreateOffscreenPlainSurface(p.BackBufferWidth,p.BackBufferHeight,p.BackBufferFormat,D3DPOOL_SYSTEMMEM,&cpu,nullptr));
        CHECK(d->GetRenderTargetData(rt,cpu));
        D3DLOCKED_RECT r={};CHECK(cpu->LockRect(&r,nullptr,D3DLOCK_READONLY));
        auto rgb=[&](int x,int y){return reinterpret_cast<DWORD*>(static_cast<BYTE*>(r.pBits)+y*r.Pitch)[x]&0xffffff;};
        printf("frame %d: %06lx %06lx\n",frame,rgb(200,100),rgb(10,10));
        if(rgb(200,100)!=(c&0xffffff)||rgb(10,10)!=0x183042)return 7;
        CHECK(cpu->UnlockRect());cpu->Release();rt->Release();
        CHECK(d->Present(nullptr,nullptr,nullptr,nullptr));
    }
    // Pace a hidden window with a fast workload. Do not require a particular
    // GPU speed, but reject a missing limiter when 30 or 60 FPS was requested.
    UINT cap=GetPrivateProfileIntW(L"Graphics",L"FrameLimit",120,L".\\Remastered\\Session\\session.ini");
    LARGE_INTEGER begin={},end={},frequency={};
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&begin);
    for(int i=0;i<24;i++){
        CHECK(d->Clear(0,nullptr,D3DCLEAR_TARGET,0xff183042,1.f,0));
        CHECK(d->Present(nullptr,nullptr,nullptr,nullptr));
    }
    QueryPerformanceCounter(&end);
    double elapsed=double(end.QuadPart-begin.QuadPart)/frequency.QuadPart;
    printf("limit=%u measured=%.2f FPS\n",cap,24.0/elapsed);
    if(cap&&elapsed<22.0/cap)return 8;
    d->Release();api->Release();DestroyWindow(window);
    return 0;
}
