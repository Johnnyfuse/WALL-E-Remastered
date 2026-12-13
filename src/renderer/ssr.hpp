    IDirect3DPixelShader9 *tracePS=nullptr,*roughPS=nullptr,*compositePS=nullptr;
    unsigned reflected=0;
    bool ssrOff=false;
    void clearSSR(){
        clearHistory();
        drop(tracePS);drop(roughPS);drop(compositePS);reflected=0;ssrOff=false;
    }
    void reflections(IDirect3DSurface9* color){
        int error=0;
        if(!compositePS&&(FAILED(d->CreatePixelShader(code_ssrTrace,&tracePS))||
            FAILED(d->CreatePixelShader(code_ssrFilter,&roughPS))||
            FAILED(d->CreatePixelShader(code_ssrCompose,&compositePS))))error=1;
        d->SetSamplerState(6,D3DSAMP_MINFILTER,D3DTEXF_POINT);
        d->SetSamplerState(6,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
        d->SetSamplerState(6,D3DSAMP_MIPFILTER,D3DTEXF_NONE);
        d->SetSamplerState(6,D3DSAMP_SRGBTEXTURE,FALSE);
        d->SetSamplerState(6,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);
        d->SetSamplerState(6,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
        d->SetSamplerState(4,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);
        d->SetSamplerState(4,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
        // Resolve after indirect lighting. Do not sample from the active target.
        if(!error&&(FAILED(d->StretchRect(color,nullptr,direct.surface,nullptr,D3DTEXF_NONE))||
          FAILED(d->SetTexture(4,direct.texture))||FAILED(d->SetTexture(5,normals.texture))||
          FAILED(d->SetTexture(6,detail.texture))))error=2;
        bool track=prevReady&&!error&&startHistory();
        if(track){
            bool pass=quad(raw.surface,motionPS,nullptr);
            d->SetRenderTarget(1,nullptr);
            if(!pass){historyFailed("MRT");track=false;}
        }
        if(!error&&!track&&!quad(raw.surface,tracePS,nullptr))error=3;
        if(!error&&!quad(filtered.surface,roughPS,raw.texture))error=4;
        const bool temporal=track&&!error&&accumulate();
        auto result=temporal?raw.texture:filtered.texture;

        float normal[]={0,0,0,0};
        if(!error&&(FAILED(d->SetPixelShaderConstantF(33,normal,1))||
          FAILED(d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_ONE))||
          FAILED(d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA))||
          !quad(color,compositePS,result,true)))error=5;
        for(int i=4;i<=6;++i)d->SetTexture(i,nullptr);
        if(!error&&temporal)advanceHistory();
        if(error){ssrOff=true;report("SSR fallback at stage %d",error);}
        else if(++reflected==1||reflected==120||reflected==390)report("SSR OK %u %ux%u",reflected,w/2,h/2);
    }
