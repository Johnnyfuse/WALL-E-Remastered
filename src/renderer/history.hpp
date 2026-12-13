    ImageRT oldSSR,oldGeometry,metadata,oldMeta;
    IDirect3DPixelShader9 *motionPS=nullptr,*accumPS=nullptr;
    bool ssrFresh=false,noHistory=false,hasHistory=false;
    unsigned presentID=0,lastID=0,stabilized=0;
    ULONGLONG historyTime=0;
    float lastView[5][4]={},lastLens[4]={};
    void clearHistory(){
        oldSSR.clear();oldGeometry.clear();metadata.clear();oldMeta.clear();
        prevReady=sharedReady=ssrFresh=false;drop(motionPS);drop(accumPS);noHistory=hasHistory=false;presentID=lastID=stabilized=0;
    }
    bool historyFailed(const char* stage){
        report("Temporal unavailable (%s), keeping spatial SSR",stage);
        noHistory=true;return false;
    }
    bool startHistory(){
        if(noHistory)return false;
        if(!accumPS){
            for(auto t:{&oldSSR,&metadata,&oldMeta})
                if(!t->make(d,w/2,h/2,D3DFMT_A16B16G16R16F))return historyFailed("texture");
            if(FAILED(d->CreatePixelShader(code_ssrMotion,&motionPS))||
               FAILED(d->CreatePixelShader(code_ssrAccumulate,&accumPS)))return historyFailed("shader");
        }
        IDirect3DSurface9* other=nullptr;
        d->GetRenderTarget(1,&other);
        if(other){drop(other);return historyFailed("occupied target");}
        if(FAILED(d->SetRenderTarget(0,raw.surface))||
           FAILED(d->SetRenderState(D3DRS_COLORWRITEENABLE1,15))||
           FAILED(d->SetRenderTarget(1,metadata.surface)))return historyFailed("MRT setup");
        return true;
    }
    bool prevReady=false,sharedReady=false;
    float reprojection[4][4]={};
    void preparePrevious(){
        prevReady=false;
        if(!prefs.temporal)return;
        if(!oldGeometry.surface&&!oldGeometry.make(d,w/2,h/2,D3DFMT_A16B16G16R16F)){
            oldGeometry.clear();return;
        }
        prevReady=true;
        const ULONGLONG now=GetTickCount64();
        bool valid=sharedReady&&presentID==lastID+1&&now-historyTime<=100;
        auto& matrix=reprojection;memset(matrix,0,sizeof(matrix));
        float travel=0;
        // Camera-space Y is down. The level's view basis uses Y up.
        for(int i=0;i<3;i++){
            float delta=view[4][i]-lastView[4][i];travel+=delta*delta;
            for(int j=0;j<3;j++){
                float sign=(i==1?-1.f:1.f)*(j==1?-1.f:1.f);
                for(int k=0;k<3;k++)matrix[i][j]+=sign*lastView[i][k]*view[j][k];
                matrix[i][3]+=(i==1?-1.f:1.f)*lastView[i][j]*(view[4][j]-lastView[4][j]);
            }
            valid=valid&&matrix[i][i]>.965f&&matrix[i][i]<1.01f;
        }
        valid=valid&&travel<2.25f&&fabsf(params[4]-lastLens[0])<.08f*params[4]&&
              fabsf(params[5]-lastLens[1])<.08f*params[5]&&fabsf(params[7]-lastLens[3])<.05f;
        matrix[3][0]=lastLens[0];matrix[3][1]=lastLens[1];matrix[3][2]=valid?1.f:0.f;
        if(!valid)for(int i=0;i<4;i++)memcpy(matrix[i],i==3?params+4:params,16);
        if(!valid)matrix[3][2]=0;
        lastID=presentID;historyTime=now;
        memcpy(lastView,view,sizeof(lastView));memcpy(lastLens,params+4,sizeof(lastLens));
        sharedReady=false;
    }
    void finishPrevious(){
        if(!prevReady)return;
        if(giFresh||ssrFresh){std::swap(oldGeometry,normals);sharedReady=true;}
        giHas=giFresh;hasHistory=ssrFresh;
    }
    bool accumulate(){
        auto& matrix=reprojection;
        const bool valid=hasHistory&&matrix[3][2]>.5f;
        float active[4]={matrix[3][0],matrix[3][1],valid?1.f:0.f,0};
        for(int k=7;k<=10;k++){
            const DWORD mode=k==7?D3DTEXF_LINEAR:D3DTEXF_POINT;
            d->SetSamplerState(k,D3DSAMP_MINFILTER,mode);d->SetSamplerState(k,D3DSAMP_MAGFILTER,mode);
            d->SetSamplerState(k,D3DSAMP_MIPFILTER,D3DTEXF_NONE);
            d->SetSamplerState(k,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);
            d->SetSamplerState(k,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
            d->SetSamplerState(k,D3DSAMP_SRGBTEXTURE,FALSE);
        }
        bool ok=SUCCEEDED(d->SetPixelShaderConstantF(34,matrix[0],3))&&SUCCEEDED(d->SetPixelShaderConstantF(37,active,1))&&
            SUCCEEDED(d->SetTexture(7,valid?oldSSR.texture:filtered.texture))&&
            SUCCEEDED(d->SetTexture(8,valid?oldGeometry.texture:normals.texture))&&
            SUCCEEDED(d->SetTexture(9,metadata.texture))&&
            SUCCEEDED(d->SetTexture(10,valid?oldMeta.texture:metadata.texture))&&
            quad(raw.surface,accumPS,filtered.texture);
        for(int k=7;k<=10;k++)d->SetTexture(k,nullptr);
        if(!ok)return historyFailed("accumulate");
        if(valid)++stabilized;
        if(!hasHistory||reflected==119||reflected==389)
            report("Temporal OK %u, retained %u",reflected+1,stabilized);
        return true;
    }
    void advanceHistory(){
        // Exchange ownership after composition, when all samplers are detached.
        std::swap(oldSSR,raw);std::swap(oldMeta,metadata);
        ssrFresh=true;
    }
