#include "shaders.inc"
template<class T> static void drop(T*& p){if(p){p->Release();p=nullptr;}}
struct ImageRT {
    IDirect3DTexture9* texture=nullptr;
    IDirect3DSurface9* surface=nullptr;
    void clear(){drop(surface);drop(texture);}
    bool make(Device* d,UINT w,UINT h,D3DFORMAT f){
        return SUCCEEDED(d->CreateTexture(w,h,1,D3DUSAGE_RENDERTARGET,f,D3DPOOL_DEFAULT,&texture,nullptr))
            && SUCCEEDED(texture->GetSurfaceLevel(0,&surface));
    }
};
struct Preserve {
    Device* d;
    IDirect3DSurface9 *color=nullptr,*depth=nullptr;
    IDirect3DStateBlock9* state=nullptr;
    D3DVIEWPORT9 vp={};
    explicit Preserve(Device* d):d(d){}
    bool save(){
        return SUCCEEDED(d->GetRenderTarget(0,&color)) && color &&
           SUCCEEDED(d->GetDepthStencilSurface(&depth)) && depth &&
           SUCCEEDED(d->GetViewport(&vp)) && SUCCEEDED(d->CreateStateBlock(D3DSBT_ALL,&state));
    }
    void restore(){
        d->SetTexture(0,nullptr);d->SetTexture(1,nullptr);d->SetTexture(2,nullptr);d->SetTexture(3,nullptr);
        d->SetRenderTarget(0,color);
        d->SetDepthStencilSurface(depth);
        state->Apply();
        d->SetViewport(&vp);
    }
    ~Preserve(){drop(state);drop(color);drop(depth);}
};
