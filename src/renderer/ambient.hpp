#include <cmath>
struct DepthPass {
    Device* d;
    IDirect3DTexture9* zTex=nullptr;
    IDirect3DSurface9 *z=nullptr,*sink=nullptr,*target=nullptr,*mainZ=nullptr;
    ImageRT raw,filtered,spot,detail;
    #include "bounce.hpp"
    #include "history.hpp"
    #include "ssr.hpp"
    LampSet lights;
    ShadowAtlas maps;
    float view[5][4]={};
    IDirect3DPixelShader9 *lamp=nullptr,*merge=nullptr;
    IDirect3DPixelShader9* horizon=nullptr;
    bool horizonOff=false;
    IDirect3DPixelShader9 *ambient=nullptr,*smooth=nullptr,*apply=nullptr;
    UINT w=0,h=0,num=0,frames=0;
    bool off=false,done=false,fresh=true,valid=false;
    float params[16]={};
    #include "sun.hpp"
    #include "air.hpp"
    explicit DepthPass(Device* device):d(device){}
    ~DepthPass(){reset();}
    void reset(){
        clearAir();clearSSR();clearBounce();maps.release();drop(lamp);drop(merge);spot.clear();detail.clear();lights=LampSet{};
        drop(z);drop(zTex);drop(sink);drop(target);drop(mainZ);
        drop(horizon);horizonOff=false;
        drop(ambient);drop(smooth);drop(apply);raw.clear();filtered.clear();
        missing=0;lastLight=0;haveKey=captured=false;picked=candidate=sawVolume=alternative=false;params[15]=0;
        num=frames=0;off=done=valid=false;fresh=true;
    }
    void present(){
        ++presentID;
        maps.endFrame();lights.advance();lightFrame();picked=false;params[15]=0;
        num=0;done=valid=false;fresh=true;drop(target);drop(mainZ);}
    DWORD rs(D3DRENDERSTATETYPE state){DWORD v=0;d->GetRenderState(state,&v);return v;}
    void fail(const char* why){if(!off)report("AO fallback: %s",why);off=true;}
    bool init(UINT x,UINT y){
        if(apply)return w==x && h==y;
        w=x;h=y;
        return SUCCEEDED(d->CreateTexture(w,h,1,D3DUSAGE_DEPTHSTENCIL,(D3DFORMAT)MAKEFOURCC('I','N','T','Z'),D3DPOOL_DEFAULT,&zTex,nullptr))
         && SUCCEEDED(zTex->GetSurfaceLevel(0,&z))
         && detail.make(d,w,h,D3DFMT_A8R8G8B8) && SUCCEEDED(detail.texture->GetSurfaceLevel(0,&sink))
         && raw.make(d,w/2,h/2,D3DFMT_A16B16G16R16F) && filtered.make(d,w/2,h/2,D3DFMT_A16B16G16R16F)
         && SUCCEEDED(d->CreatePixelShader(code_ao,&ambient)) && SUCCEEDED(d->CreatePixelShader(code_denoise,&smooth))
         && SUCCEEDED(d->CreatePixelShader(code_applyAO,&apply));
    }
    void cleared(DWORD n,const D3DRECT*,float value){
        if(off||n||value<0.999f)return;
        IDirect3DSurface9* cur=nullptr;
        if(SUCCEEDED(d->GetDepthStencilSurface(&cur)) && cur && cur==mainZ){num=0;fresh=true;maps.started=false;maps.f=ShadowAtlas::Frame{};}
        drop(cur);
    }
    template<class Draw,class Base> void record(Draw fn,bool tile,Base base,bool mesh){
        if(off||done||!rs(D3DRS_ZWRITEENABLE)||!rs(D3DRS_ZENABLE)||rs(D3DRS_STENCILENABLE))return;
        D3DVIEWPORT9 vp={};
        if(FAILED(d->GetViewport(&vp)) || vp.X || vp.Y || vp.Width<640 || vp.Height<360)return;
        IDirect3DSurface9 *rt=nullptr,*ds=nullptr;
        d->GetRenderTarget(0,&rt);d->GetDepthStencilSurface(&ds);
        if(!rt || !ds){drop(rt);drop(ds);return;}
        if(!target){
            IDirect3DSurface9* bb=nullptr;
            d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&bb);
            D3DSURFACE_DESC a={}; if(bb)bb->GetDesc(&a);drop(bb);
            if(vp.Width!=a.Width || vp.Height!=a.Height){drop(rt);drop(ds);return;}
            if(!init(a.Width,a.Height)){fail("setup");drop(rt);drop(ds);return;}
            target=rt;target->AddRef();mainZ=ds;mainZ->AddRef();
        }
        bool match=rt==target && ds==mainZ && vp.Width==w && vp.Height==h;
        drop(rt);drop(ds);if(!match)return;
        // Mirror only depth-writing scene draws. Retain the original alpha test.
        DWORD mask=rs(D3DRS_COLORWRITEENABLE);
        // The sky dome has a different near plane from the level.
        float projection[4]={};
        if(FAILED(d->GetVertexShaderConstantF(12,projection,1))||projection[3]<-.5f || projection[3]>=0)return;
        if(num==0||num==10)d->GetVertexShaderConstantF(5,view[0],5);
        remember();
        bool ok=SUCCEEDED(d->SetDepthStencilSurface(nullptr)) && SUCCEEDED(d->SetRenderTarget(0,sink))
             && SUCCEEDED(d->SetDepthStencilSurface(z)) && SUCCEEDED(d->SetViewport(&vp))
             && SUCCEEDED(d->SetRenderState(D3DRS_COLORWRITEENABLE,0));
        if(ok && fresh)ok=SUCCEEDED(d->Clear(0,nullptr,D3DCLEAR_ZBUFFER|D3DCLEAR_TARGET,0,1,0));
        if(tile)d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);
        if(ok)ok=SUCCEEDED(fn());
        if(ok && (prefs.shadows>0||prefs.volume>0) && mesh && mask && !rs(D3DRS_ALPHABLENDENABLE))
            maps.cast(d,base,sink,z,vp,worldLight,lastLight,lights,valid&&sawVolume&&!alternative);
        if(tile)d->SetRenderState(D3DRS_ALPHATESTENABLE,TRUE);
        d->SetDepthStencilSurface(nullptr);d->SetRenderTarget(0,target);d->SetDepthStencilSurface(mainZ);
        d->SetViewport(&vp);d->SetRenderState(D3DRS_COLORWRITEENABLE,mask);
        if(!ok){fail("mirror");return;}
        fresh=false;++num;
    }
    void camera(Preserve& saved){
        done=false;
        if(off)return;
        if(frames<2)report("AO input %u draws, match %d/%d size %ux%u",num,target==saved.color,mainZ==saved.depth,w,h);
        ++frames;
        if(num<2 || target!=saved.color || mainZ!=saved.depth)return;
        float m[16]={};
        if(alternative)memcpy(m,backup[10],sizeof(m));
        else if(FAILED(d->GetVertexShaderConstantF(10,m,4)))return;
        if(!(m[0]>.1f && m[5]>.1f && m[10]>=.999f && m[10]<1.2f && m[11]<0 && m[14]==1))return;
        params[0]=1.f/w;params[1]=1.f/h;params[2]=2.f/w;params[3]=2.f/h;
        params[4]=2.f/m[0];params[5]=2.f/m[5];params[6]=m[10];params[7]=-m[11];
        params[8]=w*.5f;params[9]=h*.5f;params[10]=m[5]*h*.5f;params[11]=1.f;
        valid=true;
    }
    bool quad(IDirect3DSurface9* dst,IDirect3DPixelShader9* ps,IDirect3DTexture9* extra,bool final=false){
        if(FAILED(d->SetRenderTarget(0,dst)) || FAILED(d->SetTexture(1,extra)) || FAILED(d->SetPixelShader(ps)))return false;
        float x=(final?w:w/2)-.5f,y=(final?h:h/2)-.5f;
        const float v[4][6]={{-.5f,-.5f,0,1,0,0},{x,-.5f,0,1,1,0},{-.5f,y,0,1,0,1},{x,y,0,1,1,1}};
        d->SetRenderState(D3DRS_COLORWRITEENABLE,final?7:15);
        d->SetRenderState(D3DRS_ALPHABLENDENABLE,final);
        bool ok=SUCCEEDED(d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,v,sizeof(v[0])));
        d->SetTexture(1,nullptr);
        return ok;
    }

#ifdef QA_PATH
    void dump(const wchar_t* tag){
        if(frames!=390)return;
        D3DSURFACE_DESC a={};target->GetDesc(&a);
        IDirect3DSurface9* dst=nullptr;
        HRESULT hr=d->CreateRenderTarget(w,h,a.Format,D3DMULTISAMPLE_NONE,0,FALSE,&dst,nullptr);
        if(SUCCEEDED(hr))hr=d->StretchRect(target,nullptr,dst,nullptr,D3DTEXF_NONE);
        using Save=HRESULT(WINAPI *)(LPCWSTR,int,IDirect3DSurface9*,const PALETTEENTRY*,const RECT*);
        auto save=(Save)GetProcAddress(GetModuleHandleW(L"d3dx9_32.dll"),"D3DXSaveSurfaceToFileW");
        wchar_t path[MAX_PATH]={};
        swprintf_s(path,L"%s%u%s.bmp",QA_PATH,frames,tag);
        if(SUCCEEDED(hr) && save)hr=save(path,0,dst,nullptr,nullptr);
        report("QA frame %u, save=%d, hr=%08x",frames,!!save,hr);
        drop(dst);
    }
#endif
    void localLights(IDirect3DSurface9* color,bool test=false){
        if(!lights.available||!lights.live)return;
        float data[80]={};
        unsigned count=lights.pack(data,view,params[4]*.5f,params[5]*.5f,frames);
        if(!count)return;
        if(!lamp){
            if(!spot.make(d,w/2,h/2,D3DFMT_A16B16G16R16F)||FAILED(d->CreatePixelShader(code_illuminate,&lamp))||
               FAILED(d->CreatePixelShader(code_mergeLights,&merge))){
                lights.available=false;report("Local light setup failed");return;
            }
            report("Local light ready, %u sources, material gloss=%.2f",count,std::min(1.f,prefs.pbr));
        }
        maps.select(d,lights,count,test,frames);
        airCount=count;
        float grid[]={params[8],params[9],params[10],float(count)};
        if(FAILED(d->SetPixelShaderConstantF(2,grid,1))||FAILED(d->SetPixelShaderConstantF(4,data,count*2))||
          !quad(spot.surface,lamp,detail.texture)||
          FAILED(d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_DESTCOLOR))||
          FAILED(d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_ONE))||
          !quad(color,merge,spot.texture,true)){
            report("Local light filter failed");lights.available=false;
        }
    }
    void paint(Preserve& saved){
        if(!valid||off)return;
        valid=false;
        for(int i=0;i<2;++i){
            d->SetSamplerState(i,D3DSAMP_MINFILTER,D3DTEXF_POINT);
            d->SetSamplerState(i,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
        }
        maps.bind(d,view,frames);
        float scales[8]={prefs.shadows,prefs.ao?1.f:0.f,prefs.ssr,prefs.volume,prefs.lamps,std::min(1.f,prefs.pbr),0,0};
        if(FAILED(d->SetTexture(0,zTex))||FAILED(d->SetPixelShaderConstantF(0,params,4))){
            fail("depth inputs");return;
        }
        // Use the spare denoising buffer until the shadow pass consumes it.
        // On failure discard its contents and keep the legacy SSAO route.
        bool advanced=prefs.ao&&prefs.aoTier>0&&!horizonOff;
        if(advanced){
            scales[1]=0;
            scales[6]=prefs.aoTier>=2?4.f:3.f;
            scales[7]=prefs.aoTier>=2?5.f:4.f;
            if((!horizon&&FAILED(d->CreatePixelShader(code_gtao,&horizon))) ||
               FAILED(d->SetPixelShaderConstantF(49,scales,2)) || !quad(filtered.surface,horizon,nullptr)){
                advanced=false;horizonOff=true;scales[1]=1;scales[6]=scales[7]=0;
                report("GTAO unavailable, using SSAO");
            }
        }
        if(!advanced&&FAILED(d->SetPixelShaderConstantF(49,scales,2))){fail("settings");return;}
        if(!quad(raw.surface,ambient,advanced?filtered.texture:nullptr) ||
           !quad(filtered.surface,smooth,raw.texture) ||
           !quad(saved.color,apply,filtered.texture,true))fail("filter");
        else if(frames==1||frames==120){
            report("AO OK %u mirrored draws, near %f, z %.6f",num,params[7],params[6]);
            report("Occlusion %s frame=%u slices=%.0f steps=%.0f",advanced?"GTAO":prefs.ao?"SSAO":"off",frames,scales[6],scales[7]);
        }
        airCount=0;
        if(!off&&prefs.lamps>0)localLights(saved.color);
        giFresh=ssrFresh=prevReady=false;
        if(!off && !bounceOff&&(prefs.bounce||prefs.ssr>0)){
            preparePrevious();indirect(saved.color);
        }
        if(!off&&!bounceOff&&!ssrOff&&prefs.ssr>0)reflections(saved.color);
        finishPrevious();
#ifdef QA_PATH
        dump(L"before");
#endif
        if(!off&&!airOff&&prefs.volume>0)scatter(saved.color);
        d->SetTexture(2,nullptr);d->SetTexture(3,nullptr);
#ifdef QA_PATH
        dump(L"post");
#endif
    }
};
