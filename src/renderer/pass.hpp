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
#include "hash.hpp"
#include "lamps.hpp"
#include "atlas.hpp"
#include "ambient.hpp"
#include "material.hpp"
struct ShadowPass {
    Relief relief;
    DepthPass depth;
    Device* d;
    ULONGLONG passes=0;
    bool stencil=false,volume=false,disabled=false,diagnosed=false;
    D3DSURFACE_DESC desc={};
    IDirect3DSurface9* ms=nullptr;
    ImageRT resolved,reduced,mid,wide;
    IDirect3DPixelShader9 *down=nullptr,*kernel=nullptr,*combine=nullptr;
    UINT w=0,h=0;
    explicit ShadowPass(Device* d):relief(d),depth(d),d(d){}
    ~ShadowPass(){release();}
    void release(){
        drop(ms);resolved.clear();reduced.clear();mid.clear();wide.clear();
        drop(down);drop(kernel);drop(combine);
    }
    void reset(){relief.reset();depth.reset();release();stencil=volume=disabled=false;}
    unsigned priorPanel=0,removed=0;
    float priorMatrix[12]={};
    bool fakeCopy(UINT n){
        unsigned prev=priorPanel;priorPanel=0;
        if(!(n==12||n==16||n==32||n==38||n==46||n==82)||!rs(D3DRS_ALPHATESTENABLE)||
            rs(D3DRS_ALPHABLENDENABLE)||!rs(D3DRS_ZWRITEENABLE)||!rs(D3DRS_ZENABLE))return false;
        IDirect3DBaseTexture9* tex=nullptr;
        unsigned id=0;DWORD len=4;
        if(SUCCEEDED(d->GetTexture(0,&tex))&&tex)tex->GetPrivateData(key,&id,&len);
        drop(tex);
        if((id==0xd5fdd0b6&&n==46)||(id==0xbe1b00ef&&(n==38||n==82))){
            if(SUCCEEDED(d->GetVertexShaderConstantF(14,priorMatrix,3)))priorPanel=id;
            return false;
        }
        if(!((prev==0xd5fdd0b6&&id==0xcdf00da6&&n==12)||
             (prev==0xbe1b00ef&&id==0x03f8d701&&(n==16||n==32))))return false;
        float now[12]={};
        if(FAILED(d->GetVertexShaderConstantF(14,now,3))||memcmp(now,priorMatrix,sizeof(now)))return false;
        if(++removed<=5)report("SSR replaced %08x, %u triangles",id,n);
        return true;
    }
    void present(){++relief.hdFrame;priorPanel=0;depth.present();volume=false;}
    void state(D3DRENDERSTATETYPE s,DWORD v){
        if(s==D3DRS_STENCILENABLE)stencil=(v!=0);
    }
    DWORD rs(D3DRENDERSTATETYPE s){DWORD v=0;d->GetRenderState(s,&v);return v;}
    bool prepare(const D3DSURFACE_DESC& a){
        if(combine && a.Width==desc.Width && a.Height==desc.Height && a.Format==desc.Format &&
           a.MultiSampleType==desc.MultiSampleType && a.MultiSampleQuality==desc.MultiSampleQuality)return true;
        release();desc=a;
        // Native shadow volumes have their own mask, independent of the atlas.
        UINT cap=prefs.shadowTier>=2?720u:prefs.shadowTier==1?540u:360u;
        h=std::min(a.Height,cap);
        w=(a.Width*h+a.Height/2)/a.Height;
        if(a.MultiSampleType!=D3DMULTISAMPLE_NONE &&
           FAILED(d->CreateRenderTarget(a.Width,a.Height,a.Format,a.MultiSampleType,a.MultiSampleQuality,FALSE,&ms,nullptr)))return false;
        if(!resolved.make(d,a.Width,a.Height,a.Format) || !reduced.make(d,w,h,D3DFMT_A8R8G8B8) ||
           !mid.make(d,w,h,D3DFMT_A8R8G8B8) || !wide.make(d,w,h,D3DFMT_A8R8G8B8))return false;
        return SUCCEEDED(d->CreatePixelShader(code_reduce,&down)) && SUCCEEDED(d->CreatePixelShader(code_blur,&kernel))
             && SUCCEEDED(d->CreatePixelShader(code_compose,&combine));
    }
    bool blit(IDirect3DSurface9* to,IDirect3DTexture9* from,IDirect3DPixelShader9* ps,float dx,float dy,bool final=false){
        if(FAILED(d->SetRenderTarget(0,to)))return false;
        float x=(final?desc.Width:w)-.5f,y=(final?desc.Height:h)-.5f;
        const float verts[4][6]={{-.5f,-.5f,0,1,0,0},{x,-.5f,0,1,1,0},{-.5f,y,0,1,0,1},{x,y,0,1,1,1}};
        const float delta[4]={dx,dy,prefs.shadows,0};
        if(FAILED(d->SetTexture(0,from)) || FAILED(d->SetPixelShader(ps)) ||
           FAILED(d->SetPixelShaderConstantF(0,delta,1)))return false;
        if(final){
            d->SetTexture(1,reduced.texture);
            d->SetRenderState(D3DRS_COLORWRITEENABLE,7);
            d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
            d->SetRenderState(D3DRS_BLENDOP,D3DBLENDOP_ADD);
            d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_ZERO);
            d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_SRCCOLOR);
        }
        HRESULT hr=d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,verts,sizeof(verts[0]));
        d->SetTexture(0,nullptr);
        return SUCCEEDED(hr);
    }
    bool setupQuad(){
        d->SetRenderState(D3DRS_STENCILENABLE,FALSE);
        d->SetRenderState(D3DRS_ZENABLE,FALSE);
        d->SetRenderState(D3DRS_ZWRITEENABLE,FALSE);
        d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
        d->SetRenderState(D3DRS_FILLMODE,D3DFILL_SOLID);
        d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
        d->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE,FALSE);
        d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);
        d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
        d->SetRenderState(D3DRS_SRGBWRITEENABLE,FALSE);
        d->SetRenderState(D3DRS_COLORWRITEENABLE,15);
        d->SetRenderState(D3DRS_FOGENABLE,FALSE);
        for(int i=0;i<2;i++){
            d->SetSamplerState(i,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);
            d->SetSamplerState(i,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
            d->SetSamplerState(i,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);
            d->SetSamplerState(i,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
            d->SetSamplerState(i,D3DSAMP_MIPFILTER,D3DTEXF_NONE);
            d->SetSamplerState(i,D3DSAMP_SRGBTEXTURE,FALSE);
        }
        if(FAILED(d->SetVertexShader(nullptr))||FAILED(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1)))return false;
        return true;
    }
    template<class Draw> int soften(Preserve& saved,Draw& fn){
        if(FAILED(d->SetRenderTarget(0,ms?ms:resolved.surface)))return 1;
        if(FAILED(d->Clear(0,nullptr,D3DCLEAR_TARGET,0xffffffff,1,0)))return 2;
        // Reuse exactly the game's original stencil test, blend and distance fade.
        if(FAILED(fn()))return 3;
        if(FAILED(d->SetDepthStencilSurface(nullptr)))return 4;
        if(FAILED(d->SetRenderTarget(0,reduced.surface)))return 5;
        if(ms && FAILED(d->StretchRect(ms,nullptr,resolved.surface,nullptr,D3DTEXF_NONE)))return 6;
        if(!setupQuad())return 7;
        if(!blit(reduced.surface,resolved.texture,down,.25f/w,.25f/h))return 8;
        // Retain a penumbra while recovering detail near the tracks.
        float spread=1.f+.30f*std::max(0.f,h/360.f-1.f);
        if(!blit(mid.surface,reduced.texture,kernel,spread/w,0))return 9;
        if(!blit(wide.surface,mid.texture,kernel,0,spread/h))return 10;
        if(!blit(saved.color,wide.texture,combine,0,0,true))return 11;
        return 0;
    }
    template<class Draw> HRESULT draw(const char* name,D3DPRIMITIVETYPE type,UINT n,Draw fn){
        if(!disabled && !depth.off && !stencil && depth.target && type>=D3DPT_TRIANGLELIST){
            if((n==2||n==8||n==44)&&rs(D3DRS_ALPHABLENDENABLE)&&rs(D3DRS_DESTBLEND)==D3DBLEND_ONE&&rs(D3DRS_ZENABLE))
                depth.lights.observe(d,n,true,depth.target);
            if((n==48||n==2) && rs(D3DRS_ZWRITEENABLE)&&!rs(D3DRS_ALPHABLENDENABLE))depth.lights.observe(d,n,false,depth.target);
        }
        if(!disabled && !depth.off && !depth.valid && !depth.done && depth.missing>=2 && !depth.sawVolume &&
            depth.num>=12 && !volume && !stencil && !rs(D3DRS_ZWRITEENABLE) && rs(D3DRS_ALPHABLENDENABLE)){
            Preserve probe(d);
            if(probe.save() && probe.color==depth.target && probe.depth==depth.mainZ){
                depth.alternative=true;
#ifndef FIXED_LIGHT
                depth.project([](){return D3D_OK;},true);
#endif
                depth.camera(probe);
                if(depth.frames==1 || depth.frames==150)report("Independent AO: valid=%d candidate=%d light=%.3f",depth.valid,depth.candidate,depth.params[15]);
            }
        }
        if(depth.valid && !depth.off && (!rs(D3DRS_ZWRITEENABLE) || !rs(D3DRS_ZENABLE))){
            Preserve frame(d);
            depth.done=true;
            if(frame.save() && frame.color==depth.target && frame.depth==depth.mainZ){
                if(SUCCEEDED(d->SetDepthStencilSurface(nullptr)) && setupQuad()){
                    d->SetRenderState(D3DRS_BLENDOP,D3DBLENDOP_ADD);
                    d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_ZERO);
                    d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_SRCCOLOR);
                    depth.paint(frame);
                }
                frame.restore();
            }
            depth.valid=false;
        }
        if(!disabled && !stencil && type>=D3DPT_TRIANGLELIST) {
            // Zouna's indexed terrain tiles are 26-triangle strips. Their
            // material opacity cuts holes into the depth copy at layer joins.
            // Suppress the cutout only for the auxiliary depth rasterization.
            bool tile=type==D3DPT_TRIANGLESTRIP && n==26 && !strcmp(name,"DrawIndexedPrimitive")
                && rs(D3DRS_ALPHATESTENABLE) && rs(D3DRS_ALPHAFUNC)==D3DCMP_GREATER && !rs(D3DRS_ALPHAREF);
            if(prefs.ssr>0&&!depth.done&&depth.target&&depth.reflected&&!depth.ssrOff&&!depth.bounceOff&&!depth.off&&
               relief.ready&&!strcmp(name,"DrawIndexedPrimitive")&&fakeCopy(n))return D3D_OK;
            depth.record([&](){
                if(!rs(D3DRS_ALPHABLENDENABLE) &&
                   (!strcmp(name,"DrawIndexedPrimitive")||!strcmp(name,"DrawPrimitive")))return relief.draw(fn,true,tile);
                return fn();
            },tile,fn,!strcmp(name,"DrawIndexedPrimitive")||!strcmp(name,"DrawPrimitive"));
            if((!depth.done||depth.alternative) && (!strcmp(name,"DrawIndexedPrimitive")||!strcmp(name,"DrawPrimitive")) &&
               rs(D3DRS_ZWRITEENABLE) && rs(D3DRS_ZENABLE) && !rs(D3DRS_ALPHABLENDENABLE) && rs(D3DRS_COLORWRITEENABLE)){
                float proj[4]={};d->GetVertexShaderConstantF(12,proj,1);
                if((prefs.relief>0||prefs.pbr>0||prefs.hd)&&proj[3]>=-.5f && proj[3]<0)return relief.draw(fn);
            }
        }
        if(disabled||!stencil)return fn();
        if(type==D3DPT_TRIANGLELIST && rs(D3DRS_COLORWRITEENABLE)==0 && rs(D3DRS_TWOSIDEDSTENCILMODE)){
            depth.sawVolume=true;volume=true;
#ifdef FIXED_LIGHT
            return fn();
#else
            return depth.project(fn);
#endif
        }
        if(!diagnosed && n==2 && type==D3DPT_TRIANGLESTRIP){
            report("stencil quad %s vol=%d st=%d ref=%u pass=%d z=%d alpha=%d blend=%u/%u mask=%x",name,volume,rs(D3DRS_STENCILFUNC),rs(D3DRS_STENCILREF),rs(D3DRS_STENCILPASS),rs(D3DRS_ZENABLE),rs(D3DRS_ALPHABLENDENABLE),rs(D3DRS_SRCBLEND),rs(D3DRS_DESTBLEND),rs(D3DRS_COLORWRITEENABLE));
            diagnosed=true;
        }
        if(!volume || type!=D3DPT_TRIANGLESTRIP || n!=2 || strcmp(name,"DrawPrimitiveUP") ||
           rs(D3DRS_STENCILFUNC)!=D3DCMP_LESSEQUAL || rs(D3DRS_STENCILREF)!=1 ||
           rs(D3DRS_STENCILPASS)!=D3DSTENCILOP_KEEP || rs(D3DRS_ZENABLE) || !rs(D3DRS_ALPHABLENDENABLE) ||
           rs(D3DRS_SRCBLEND)!=D3DBLEND_SRCALPHA || rs(D3DRS_DESTBLEND)!=D3DBLEND_INVSRCALPHA ||
           rs(D3DRS_COLORWRITEENABLE)!=7)return fn();
        volume=false;
        Preserve saved(d);D3DSURFACE_DESC a={};
        if(!saved.save() || FAILED(saved.color->GetDesc(&a)) || saved.vp.Width!=a.Width || saved.vp.Height!=a.Height ||
           a.Width<320 || a.Height<180 || (a.Format!=D3DFMT_A8R8G8B8 && a.Format!=D3DFMT_X8R8G8B8)){
            if(!passes)report("skip %ux%u viewport %ux%u",a.Width,a.Height,saved.vp.Width,saved.vp.Height);
            ++passes;return fn();}
        if(!prepare(a)){disabled=true;release();report("Shadow pass unavailable: allocation");return fn();}
        if(!depth.alternative)depth.camera(saved);
        int error=soften(saved,fn);
        if(error)depth.valid=false;
        saved.restore();
        if(error){disabled=true;report("Shadow pass fallback at stage %d",error);return fn();}
        d->SetStreamSource(0,nullptr,0,0);
        if(++passes==1)report("Soft shadow OK: %ux%u, mask=%ux%u",a.Width,a.Height,w,h);
        return D3D_OK;
    }
};

