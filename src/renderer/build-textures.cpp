#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d9.h>
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>
#include <map>
#include "material.inc"
using Device=IDirect3DDevice9;
#include "preserve.hpp"
#include "bank.inc"
#include <memory>
using namespace std;
void report(const char*,...){}
struct Pref {bool hd=true;unsigned textureScale=4,materialTier=2;}prefs;
struct HD {
 Device* d;
 FILE* file=nullptr;
 static const SurfaceInfo* locate(unsigned id){return lower_bound(begin(bank),end(bank),id,[](const auto& f,unsigned n){return f.id<n;});}
 struct Material { IDirect3DTexture9* hd=nullptr;unsigned hdId=0,hdDim=0,hdCost=0,hdTime=0,retry=0;};
 map<unsigned,Material> cache;
 #include "hd.hpp"
};
int wmain(int argc,wchar_t** argv){
 if(argc!=3)return 1;
 auto api=Direct3DCreate9(D3D_SDK_VERSION);if(!api)return 2;
 HWND window=CreateWindowA("STATIC","Texture builder",0,0,0,64,64,nullptr,nullptr,nullptr,nullptr);
 D3DPRESENT_PARAMETERS pp={};pp.Windowed=1;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;pp.BackBufferWidth=64;pp.BackBufferHeight=64;pp.EnableAutoDepthStencil=1;pp.AutoDepthStencilFormat=D3DFMT_D16;
 Device* d=nullptr;
 if(FAILED(api->CreateDevice(0,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&d)))return 2;
 HD h={d};if(_wfopen_s(&h.file,argv[1],L"rb")||!h.initHD())return 3;
 FILE* dst=nullptr;
 if(_wfopen_s(&dst,argv[2],L"wbx"))return 9;
 char signature[16]="WALLE-RGB4-023";
 signature[15]=h.steamShared?1:0;
 if(fwrite(signature,1,16,dst)!=16)return 6;
 vector<SurfaceInfo> order(begin(bank),end(bank));
 sort(order.begin(),order.end(),[](const auto& a,const auto& b){return a.offset<b.offset;});
 for(const auto& b:order){
    if(_ftelli64(dst)!=16+8LL*b.offset)return 7;
    // Reserved font slots in the 0.23 cache layout have no texture data.
    if(h.kinds[HD::locate(b.id)-bank]==255){
        if(_fseeki64(dst,64LL*b.dim*b.dim,SEEK_CUR))return 7;
        continue;
    }
    HD::Material m={};m.hdId=b.id;m.hdDim=b.dim;
    d->SetSamplerState(0,D3DSAMP_ADDRESSU,D3DTADDRESS_WRAP);
    d->SetSamplerState(0,D3DSAMP_ADDRESSV,D3DTADDRESS_WRAP);
    d->BeginScene();bool ok=h.renderHD(m,4);d->EndScene();
    if(!ok)return 4;
    unsigned n=4*b.dim;
    IDirect3DSurface9* t=nullptr,*st=nullptr;
    D3DLOCKED_RECT lock={};
    m.hd->GetSurfaceLevel(0,&t);d->CreateOffscreenPlainSurface(n,n,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&st,nullptr);
    if(!st||FAILED(d->GetRenderTargetData(t,st))||FAILED(st->LockRect(&lock,nullptr,D3DLOCK_READONLY)))return 5;
    for(unsigned y=0;y<n;y++)
        if(fwrite((BYTE*)lock.pBits+lock.Pitch*y,4,n,dst)!=n)return 7;
    st->UnlockRect();drop(st);drop(t);h.retire(m);
 }
 bool valid=_ftelli64(dst)==8147917840LL;
 if(fclose(dst))return 8;
 fclose(h.file);h.resetHD();drop(d);drop(api);DestroyWindow(window);
 return valid?0:10;
}
