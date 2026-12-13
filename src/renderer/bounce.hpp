    ImageRT direct,normals;
    IDirect3DPixelShader9 *geoPS=nullptr,*gatherPS=nullptr,*filterPS=nullptr,*resolvePS=nullptr;
    ImageRT oldGI;
    IDirect3DPixelShader9* giPS=nullptr;
    bool giHas=false,giFresh=false,giFailed=false;
    unsigned giCount=0;
    bool startGI(){
        if(giFailed)return false;
        if(giPS)return true;
        if(!oldGI.make(d,w/2,h/2,D3DFMT_A16B16G16R16F)||
            FAILED(d->CreatePixelShader(code_giAccumulate,&giPS))){
            oldGI.clear();drop(giPS);giFailed=true;
            report("SSGI temporal unavailable, spatial only");return false;
        }
        return true;
    }
    bool stabilizeGI(){
        bool reuse=giHas&&reprojection[3][2]>.5f;
        float lens[]={reprojection[3][0],reprojection[3][1],reuse?1.f:0.f,0};
        bool ok=SUCCEEDED(d->SetPixelShaderConstantF(34,reprojection[0],3))&&
            SUCCEEDED(d->SetPixelShaderConstantF(37,lens,1))&&
            SUCCEEDED(d->SetTexture(7,oldGI.texture))&&
            SUCCEEDED(d->SetTexture(8,reuse?oldGeometry.texture:normals.texture))&&
            quad(filtered.surface,giPS,raw.texture);
        d->SetTexture(7,nullptr);d->SetTexture(8,nullptr);
        if(!ok){giFailed=true;report("SSGI reprojection failed, spatial only");}
        if(ok&&reuse)++giCount;
        return ok;
    }

    bool bounceOff=false;
    unsigned bounced=0;
    void clearBounce(){
        oldGI.clear();drop(giPS);giHas=giFresh=giFailed=false;giCount=0;
        drop(geoPS);drop(gatherPS);drop(filterPS);drop(resolvePS);
        direct.clear();normals.clear();bounceOff=false;bounced=0;
    }
    void indirect(IDirect3DSurface9* color){
        if(!resolvePS){
            D3DSURFACE_DESC desc={};
            if(FAILED(color->GetDesc(&desc))||!direct.make(d,w,h,desc.Format)||
               !normals.make(d,w/2,h/2,D3DFMT_A16B16G16R16F)||
               FAILED(d->CreatePixelShader(code_bounceGeometry,&geoPS))||
               FAILED(d->CreatePixelShader(code_bounceGather,&gatherPS))||
               FAILED(d->CreatePixelShader(code_bounceSmooth,&filterPS))||
               FAILED(d->CreatePixelShader(code_bounceResolve,&resolvePS))){
                bounceOff=true;report("Bounce fallback: setup");return;
            }
        }
        for(int k=4;k<=8;k++){
            d->SetSamplerState(k,D3DSAMP_MINFILTER,D3DTEXF_POINT);d->SetSamplerState(k,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
            d->SetSamplerState(k,D3DSAMP_MIPFILTER,D3DTEXF_NONE);
            d->SetSamplerState(k,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);d->SetSamplerState(k,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
            d->SetSamplerState(k,D3DSAMP_SRGBTEXTURE,FALSE);
        }
        float ctrl[]={9.2f,9.4f,1.f,1.f};
        const bool track=prefs.bounce&&prevReady&&startGI();
        const unsigned phase=track?(presentID%16):0;
        float rotation[]={(phase*7%16)/16.f,(phase*11%16)/16.f,0,0};
        int error=0;
        if(FAILED(d->StretchRect(color,nullptr,direct.surface,nullptr,D3DTEXF_NONE)))error=1;
        else if(FAILED(d->SetPixelShaderConstantF(0,params,4))||FAILED(d->SetPixelShaderConstantF(32,ctrl,1))||
                FAILED(d->SetTexture(0,zTex))||FAILED(d->SetTexture(4,direct.texture)))error=2;
        else if(!quad(normals.surface,geoPS,detail.texture))error=3;
        else if(!prefs.bounce){
            // SSR can still consume geometry and resolved colour without a bounce.
            d->SetTexture(4,nullptr);
            if(FAILED(d->SetRenderTarget(0,color)))bounceOff=true;
            return;
        }
        else if(FAILED(d->SetRenderTarget(0,raw.surface))||FAILED(d->SetTexture(5,normals.texture))||
                FAILED(d->SetTexture(6,detail.texture))||FAILED(d->SetPixelShaderConstantF(51,rotation,1))||
                !quad(raw.surface,gatherPS,nullptr))error=4;
        else if(!quad(filtered.surface,filterPS,raw.texture))error=5;
        // Reuse AO targets once their shading is in the scene. A wider second
        // pass suppresses spiral banding while retaining the depth discontinuities.
        ctrl[3]=2.f;
        if(!error && (FAILED(d->SetPixelShaderConstantF(32,ctrl,1)) ||
                      !quad(raw.surface,filterPS,filtered.texture)))error=7;

        const bool history=track&&!error&&stabilizeGI();
        if(!error&&(FAILED(d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_ONE))||
           FAILED(d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_ONE))||
           FAILED(d->SetRenderState(D3DRS_BLENDOP,D3DBLENDOP_ADD))||
           !quad(color,resolvePS,history?filtered.texture:raw.texture,true)))error=6;
        for(int k=4;k<=8;++k)d->SetTexture(k,nullptr);
        if(history&&!error){std::swap(oldGI,filtered);giFresh=true;}
        if(error){bounceOff=true;report("Bounce fallback at stage %d",error);}
        else if(++bounced==1||bounced==120||bounced==390)report("SSGI OK %u %ux%u history=%d retained=%u phase=%u rays=10x5 visibility=4",bounced,w/2,h/2,history,giCount,phase);
    }
