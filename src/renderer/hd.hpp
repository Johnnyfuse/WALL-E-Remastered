    // Render targets are DEFAULT-pool and are retired before Reset. All D3D
    // operations stay on the game's render thread. No game textures are edited.
    IDirect3DPixelShader9* reconstruct=nullptr;
    IDirect3DPixelShader9* enhanced[6]={};
    unsigned hdBytes=0,hdFrame=1,hdHits=0,hdCount=0,hdFailures=0;
    bool hdOff=false,anisotropic=false;
    DWORD aniso=1,hdLimit=0,hdScale=2,hdMax=0;
    IDirect3DTexture9* atlas=nullptr;
    static constexpr long sharedTableOffset=1528787299L;
    static bool sharedSlot(const SurfaceInfo& s){
        return s.offset>=496549888u&&s.offset<500430848u;
    }
    bool steamShared=false,packMatches=true;
    BYTE kinds[sizeof(bank)/sizeof(bank[0])]={};
#ifdef SURFACE_PATH
    FILE* resident=nullptr;
    void openResident(){
        if(_wfopen_s(&resident,(modRoot()+L"Textures4.bin").c_str(),L"rb")||!resident)return;
        char header[16]={};
        if(fread(header,1,16,resident)!=16||memcmp(header,"WALLE-RGB4-023",15)||
           _fseeki64(resident,0,SEEK_END)||_ftelli64(resident)!=8147917840LL){
            fclose(resident);resident=nullptr;return;
        }
        // Earlier packs have zero in this reserved byte. If the game
        // language changed, reconstruct only SHARED from the current bank.
        packMatches=header[15]==(steamShared?1:0);
        report("HD pack 4x ready, shared match=%d",packMatches);
    }
    bool fromPack(Material& m,UINT N,unsigned cost){
        const auto* info=locate(m.hdId);
        if(!resident||!info||(!packMatches&&sharedSlot(*info))||_fseeki64(resident,16+8LL*info->offset,SEEK_SET))return false;
        IDirect3DTexture9* tex=nullptr;
        if(d->CreateTexture(N,N,0,D3DUSAGE_AUTOGENMIPMAP,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&tex,nullptr)!=D3D_OK){
            drop(tex);return false;
        }
        D3DLOCKED_RECT lock={};
        if(FAILED(tex->LockRect(0,&lock,nullptr,0))){drop(tex);return false;}
        bool ok=true;
        for(UINT y=0;y<N&&ok;y++)ok=fread((BYTE*)lock.pBits+y*lock.Pitch,4,N,resident)==N;
        if(FAILED(tex->UnlockRect(0))||!ok||FAILED(tex->SetAutoGenFilterType(D3DTEXF_LINEAR))){drop(tex);return false;}
        tex->GenerateMipSubLevels();m.hd=tex;m.hdCost=cost;hdBytes+=cost;++hdCount;
        report("HD pack %08x %u -> %u cache=%u KiB",m.hdId,m.hdDim,N,hdBytes/1024);
        return true;
    }
#endif
    bool readAtlas(){
        // The colour bank is followed by four generated detail channels and
        // one material class byte per sorted bank entry.
        if(!file||fseek(file,1527734592L,SEEK_SET))return false;
        std::vector<DWORD> texels(512*512);
        if(fread(texels.data(),4,texels.size(),file)!=texels.size()||
           fread(kinds,1,sizeof(kinds),file)!=sizeof(kinds))return false;
        char magic[4];
        steamShared=fread(magic,1,4,file)==4&&!memcmp(magic,"SHR2",4);
        if(FAILED(d->CreateTexture(512,512,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&atlas,nullptr)))return false;
        D3DLOCKED_RECT lock={};
        if(FAILED(atlas->LockRect(0,&lock,nullptr,0)))return false;
        for(UINT y=0;y<512;y++)memcpy((BYTE*)lock.pBits+y*lock.Pitch,texels.data()+y*512,2048);
        return SUCCEEDED(atlas->UnlockRect(0));
    }
    void retire(Material& m){
        if(m.hd){hdBytes-=m.hdCost;drop(m.hd);}
    }
    void resetHD(){
#ifdef SURFACE_PATH
        if(resident){fclose(resident);resident=nullptr;}
#endif
        drop(atlas);drop(reconstruct);for(auto& ps:enhanced)drop(ps);
        hdOff=false;hdBytes=hdHits=hdCount=hdFailures=0;hdFrame=1;
    }
    bool initHD(){
        if(hdOff)return false;
        if(reconstruct)return true;
        D3DCAPS9 caps={};
        if(!readAtlas()||FAILED(d->GetDeviceCaps(&caps))||!(caps.Caps2&D3DCAPS2_CANAUTOGENMIPMAP)||
            FAILED(d->CreatePixelShader(code_rebuildHD,&reconstruct))){
            report("HD unavailable, native RGB");hdOff=true;return false;
        }
        anisotropic=(caps.TextureFilterCaps&D3DPTFILTERCAPS_MINFANISOTROPIC)!=0;
        aniso=anisotropic?std::min<DWORD>(prefs.materialTier>=2?16: prefs.materialTier==1?8:4,caps.MaxAnisotropy):1;
        const DWORD* codes[]={surface8,surface9,surface10,surface11,surface12,surface13};
        for(int i=0;i<6;i++)if(FAILED(d->CreatePixelShader(codes[i],&enhanced[i]))){
            report("HD shader unavailable %d",i);hdOff=true;return false;
        }
        hdScale=prefs.textureScale;
        if(hdScale==3&&(caps.TextureCaps&D3DPTEXTURECAPS_POW2))hdScale=2;
        hdMax=std::min(caps.MaxTextureWidth,caps.MaxTextureHeight);
#ifdef SURFACE_PATH
        if(hdScale==4)openResident();
#endif
        hdLimit=(hdScale==4?384u:hdScale==3?256u:128u)*1024*1024;
        report("HD ready %lux, anisotropy %lu, limit %lu MiB",hdScale,aniso,hdLimit>>20);
        return true;
    }
    // Each 8-byte material texel has one 4-byte colour texel in the tail.
    bool master(Material& m,IDirect3DTexture9*& source){
        const auto* item=locate(m.hdId);
        const UINT n=m.hdDim;
        if(!item||!file||fseek(file,1018489728L+item->offset/2,SEEK_SET))return false;
        std::vector<DWORD> pixels(n*n);
        if(fread(pixels.data(),4,n*n,file)!=n*n)return false;
        if(FAILED(d->CreateTexture(n,n,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&source,nullptr)))return false;
        D3DLOCKED_RECT lock={};
        if(FAILED(source->LockRect(0,&lock,nullptr,0)))return false;
        for(UINT y=0;y<n;y++)memcpy((BYTE*)lock.pBits+y*lock.Pitch,pixels.data()+y*n,n*4);
        return SUCCEEDED(source->UnlockRect(0));
    }
    bool renderHD(Material& m,UINT scale){
        const UINT n=m.hdDim,N=n*scale;
        if(N>hdMax)return false;
        const unsigned cost=(N*N*16+2)/3;
        while(hdBytes+cost>hdLimit){
            Material* cold=nullptr;
            for(auto& pair:cache){
                Material& q=pair.second;
                if(q.hd && hdFrame-q.hdTime>2 && (!cold||q.hdTime<cold->hdTime))cold=&q;
            }
            if(!cold){m.retry=hdFrame+60;return false;}
            retire(*cold);
        }
#ifdef SURFACE_PATH
        if(scale==4&&fromPack(m,N,cost))return true;
#endif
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
        IDirect3DTexture9* source=nullptr;
        bool active=master(m,source)&&SUCCEEDED(d->SetTexture(1,atlas))&&SUCCEEDED(d->SetTexture(0,source))&&
            SUCCEEDED(d->SetDepthStencilSurface(nullptr))&&SUCCEEDED(d->SetRenderTarget(0,dest));
        drop(source);
        const auto* info=locate(m.hdId);
        const BYTE kind=kinds[info-bank];
        const bool sand=kind==3||kind==4,track=kind==5;
        const float gain=(info->flags&1)?0.f:(info->flags&2)?.035f:kind==2?.069f:sand?.245f:track?.15f:.17f;
        const float ctrl[]={1.f/n,float(n),std::max(1.f,n/128.f),gain*std::min(1.f,n/64.f)};
        const float weights[]={kind==1?1.f:0.f,kind==0||kind==2?1.f:0.f,sand?1.f:0.f,track?1.f:0.f};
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
            d->SetSamplerState(1,D3DSAMP_ADDRESSU,D3DTADDRESS_WRAP);d->SetSamplerState(1,D3DSAMP_ADDRESSV,D3DTADDRESS_WRAP);
            d->SetSamplerState(1,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);d->SetSamplerState(1,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);
            d->SetSamplerState(1,D3DSAMP_MIPFILTER,D3DTEXF_NONE);d->SetSamplerState(1,D3DSAMP_SRGBTEXTURE,FALSE);
            d->SetSamplerState(1,D3DSAMP_MAXMIPLEVEL,0);
            active=SUCCEEDED(d->SetPixelShaderConstantF(1,weights,1))&&SUCCEEDED(d->SetVertexShader(nullptr))&&SUCCEEDED(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1))&&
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
        if(!m.hd){
            if(hdFrame<m.retry)return false;
            if(!renderHD(m,hdScale)&&(hdScale<=2||!renderHD(m,2)))return false;
        }
        m.hdTime=hdFrame;
        return slot.bind(d,m.hd,aniso);
    }

