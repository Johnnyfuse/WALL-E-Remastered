// From the repository root in a VS x86 Native Tools prompt:
// cl /EHsc /O2 /std:c++17 tests\MaterialMips.cpp /link d3d9.lib user32.lib
// Requires the same x86 D3DX9_32 runtime used by the game.
#include <windows.h>
#include <d3d9.h>
#include <cstdio>
#include <vector>
#include "../src/renderer/mipmaps.hpp"
int main(){
 auto api=Direct3DCreate9(D3D_SDK_VERSION);
 HWND window=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,64,64,0,0,GetModuleHandleW(nullptr),nullptr);
 D3DPRESENT_PARAMETERS p={};p.Windowed=true;p.BackBufferFormat=D3DFMT_X8R8G8B8;p.SwapEffect=D3DSWAPEFFECT_DISCARD;
 IDirect3DDevice9* d=nullptr;
 if(!api||FAILED(api->CreateDevice(0,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING,&p,&d)))return 1;
 using Mips=HRESULT(WINAPI *)(IDirect3DBaseTexture9*,const PALETTEENTRY*,UINT,DWORD);
 auto mips=(Mips)GetProcAddress(LoadLibraryExW(L"d3dx9_32.dll",0,LOAD_LIBRARY_SEARCH_SYSTEM32),"D3DXFilterTexture");
 if(!mips){puts("Missing x86 D3DX9_32 runtime");return 2;}
 unsigned compared=0;unsigned seed=4131;
 for(UINT n=4;n<=1024;n*=2){
 IDirect3DTexture9 *tex=nullptr;
 if(FAILED(d->CreateTexture(n,n,0,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&tex,nullptr)))return 3;
 IDirect3DTexture9* actual=nullptr;
 if(FAILED(d->CreateTexture(n,n,0,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&actual,nullptr)))return 4;
 std::vector<DWORD> pixels(n*n);
 for(auto& value:pixels){
     seed=seed*1664525u+1013904223u;
     value=seed;
 }
 for(auto texture:{tex,actual}){
     D3DLOCKED_RECT r={};
     if(FAILED(texture->LockRect(0,&r,nullptr,0)))return 5;
     for(UINT y=0;y<n;y++)memcpy(static_cast<BYTE*>(r.pBits)+y*r.Pitch,pixels.data()+y*n,n*4);
     if(FAILED(texture->UnlockRect(0)))return 6;
 }
 if(FAILED(mips(tex,nullptr,0,5))||!uploadMaterialMips(actual,pixels.data(),n))return 7;
 for(UINT lv=0;lv<tex->GetLevelCount();lv++){
     D3DLOCKED_RECT a={},b={};
     if(FAILED(tex->LockRect(lv,&a,nullptr,D3DLOCK_READONLY))||
        FAILED(actual->LockRect(lv,&b,nullptr,D3DLOCK_READONLY)))return 8;
     for(UINT y=0;y<(n>>lv);y++){
         if(memcmp(static_cast<BYTE*>(a.pBits)+y*a.Pitch,static_cast<BYTE*>(b.pBits)+y*b.Pitch,4*(n>>lv))){
             printf("Mismatch at %u level %u row %u\n",n,lv,y);
             return 9;
         }
     }
     compared++;
     actual->UnlockRect(lv);
     tex->UnlockRect(lv);
 }
 actual->Release();tex->Release();
 }
 d->Release();api->Release();DestroyWindow(window);
 printf("PASS: %u levels match D3DX_FILTER_BOX including alpha\n",compared);
}
