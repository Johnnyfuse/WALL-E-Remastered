    // Render targets are DEFAULT-pool and are retired before Reset. All D3D
    // operations stay on the game's render thread. No game textures are edited.
    IDirect3DPixelShader9* reconstruct=nullptr;
    IDirect3DPixelShader9* enhanced[6]={};
    unsigned hdBytes=0,hdFrame=1,hdHits=0,hdCount=0,hdFailures=0;
    bool hdOff=false,anisotropic=false;
    DWORD aniso=1;
    void retire(Material& m){
        if(m.hd){hdBytes-=m.hdCost;drop(m.hd);}
    }
    void resetHD(){
        drop(reconstruct);for(auto& ps:enhanced)drop(ps);
        hdOff=false;hdBytes=hdHits=hdCount=hdFailures=0;hdFrame=1;
    }
    bool initHD(){
        if(hdOff)return false;
        if(reconstruct)return true;
        D3DCAPS9 caps={};
        if(FAILED(d->GetDeviceCaps(&caps))||!(caps.Caps2&D3DCAPS2_CANAUTOGENMIPMAP)||
            FAILED(d->CreatePixelShader(code_rebuildHD,&reconstruct))){
            report("HD unavailable, native RGB");hdOff=true;return false;
        }
        anisotropic=(caps.TextureFilterCaps&D3DPTFILTERCAPS_MINFANISOTROPIC)!=0;
        aniso=anisotropic?std::min<DWORD>(prefs.materialTier>=2?16: prefs.materialTier==1?8:4,caps.MaxAnisotropy):1;
        const DWORD* codes[]={surface8,surface9,surface10,surface11,surface12,surface13};
        for(int i=0;i<6;i++)if(FAILED(d->CreatePixelShader(codes[i],&enhanced[i]))){
            report("HD shader unavailable %d",i);hdOff=true;return false;
        }
        report("HD ready 2x, anisotropy %lu, limit 128 MiB",aniso);
        return true;
    }
    bool renderHD(Material& m){
        const UINT n=m.hdDim,N=n*2;
        const unsigned cost=(N*N*16+2)/3;
        while(hdBytes+cost>128u*1024*1024){
            Material* cold=nullptr;
            for(auto& pair:cache){
                Material& q=pair.second;
                if(q.hd && hdFrame-q.hdTime>2 && (!cold||q.hdTime<cold->hdTime))cold=&q;
            }
            if(!cold){m.retry=hdFrame+60;return false;}
            retire(*cold);
        }
        m.retry=hdFrame+240;
        IDirect3DSurface9* other=nullptr;
        d->GetRenderTarget(1,&other);
        if(other){drop(other);return false;}
        IDirect3DTexture9* tex=nullptr;
        IDirect3DSurface9* dest=nullptr;
        Preserve saved(d);
        HRESULT hr=d->CreateTexture(N,N,0,D3DUSAGE_RENDERTARGET|D3DUSAGE_AUTOGENMIPMAP,
                        D3DFMT_A8R8G8B8,D3DPOOL_DEFAULT,&tex,nullptr);
        if(hr!=D3D_OK||!tex||FAILED(tex->GetSurfaceLevel(0,&dest))||
           FAILED(tex->SetAutoGenFilterType(D3DTEXF_LINEAR))||!saved.save()){
            drop(dest);drop(tex);
            if(++hdFailures<=3)report("HD allocation skipped %08x hr=%08x",m.hdId,hr);
            return false;
        }
        // The original texture is already bound on s0. Keep its addressing
        // mode (wrap for tiled ground, clamp for isolated model surfaces).
        bool active=SUCCEEDED(d->SetDepthStencilSurface(nullptr))&&SUCCEEDED(d->SetRenderTarget(0,dest));
        const float ctrl[]={1.f/n,float(n),0,0};
        float a=N-.5f;
        const float v[4][6]={{-.5f,-.5f,0,1,0,0},{a,-.5f,0,1,1,0},{-.5f,a,0,1,0,1},{a,a,0,1,1,1}};
        if(active){
            d->SetRenderState(D3DRS_STENCILENABLE,FALSE);d->SetRenderState(D3DRS_ZENABLE,FALSE);
            d->SetRenderState(D3DRS_ZWRITEENABLE,FALSE);d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
            d->SetRenderState(D3DRS_FILLMODE,D3DFILL_SOLID);d->SetRenderState(D3DRS_COLORWRITEENABLE,15);
            d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
            d->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE,FALSE);d->SetRenderState(D3DRS_FOGENABLE,FALSE);
            d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);d->SetRenderState(D3DRS_SRGBWRITEENABLE,FALSE);
            d->SetRenderState(D3DRS_CLIPPLANEENABLE,0);d->SetRenderState(D3DRS_DITHERENABLE,FALSE);
            d->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_POINT);d->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_POINT);
            d->SetSamplerState(0,D3DSAMP_MIPFILTER,D3DTEXF_NONE);d->SetSamplerState(0,D3DSAMP_SRGBTEXTURE,FALSE);
            d->SetSamplerState(0,D3DSAMP_MAXANISOTROPY,1);d->SetSamplerState(0,D3DSAMP_MAXMIPLEVEL,0);d->SetSamplerState(0,D3DSAMP_MIPMAPLODBIAS,0);
            active=SUCCEEDED(d->SetVertexShader(nullptr))&&SUCCEEDED(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1))&&
                SUCCEEDED(d->SetPixelShader(reconstruct))&&SUCCEEDED(d->SetPixelShaderConstantF(0,ctrl,1))&&
                SUCCEEDED(d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,v,sizeof(v[0])));
        }
        saved.restore();drop(dest);
        if(!active){drop(tex);if(++hdFailures<=3)report("HD draw skipped %08x",m.hdId);return false;}
        tex->GenerateMipSubLevels();
        m.hd=tex;m.hdCost=cost;hdBytes+=cost;++hdCount;
        report("HD built %08x %u -> %u cache=%u KiB",m.hdId,n,N,hdBytes/1024);
        return true;
    }
    struct ColorSlot {
        Device* d=nullptr;
        IDirect3DBaseTexture9* old=nullptr;
        DWORD saved[9]={};
        inline static constexpr D3DSAMPLERSTATETYPE states[]={D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV,
            D3DSAMP_MAGFILTER,D3DSAMP_MINFILTER,D3DSAMP_MIPFILTER,D3DSAMP_SRGBTEXTURE,
            D3DSAMP_MAXANISOTROPY,D3DSAMP_MIPMAPLODBIAS,D3DSAMP_MAXMIPLEVEL};
        void restore(){
            if(!d)return;
            d->SetTexture(12,old);drop(old);
            for(int i=0;i<9;i++)d->SetSamplerState(12,states[i],saved[i]);
            d=nullptr;
        }
        ~ColorSlot(){restore();}
        bool bind(Device* device,IDirect3DTexture9* tex,DWORD aniso){
            if(FAILED(device->GetTexture(12,&old)))return false;
            for(int i=0;i<9;i++)if(FAILED(device->GetSamplerState(12,states[i],saved+i))){drop(old);return false;}
            d=device;
            DWORD values[]={1,1,2,aniso>1?3u:2u,2,0,aniso,0,0};
            for(int i:{0,1,5})d->GetSamplerState(0,states[i],values+i);
            float bias=-.26f;memcpy(&values[7],&bias,4);
            for(int i=0;i<9;i++)if(FAILED(d->SetSamplerState(12,states[i],values[i]))){restore();return false;}
            if(FAILED(d->SetTexture(12,tex))){restore();return false;}
            return true;
        }
    };
    bool bindHD(Material& m,ColorSlot& slot){
        if(!prefs.hd||!m.hdDim||!initHD())return false;
        if(!m.hd&&(hdFrame<m.retry||!renderHD(m)))return false;
        m.hdTime=hdFrame;
        return slot.bind(d,m.hd,aniso);
    }

