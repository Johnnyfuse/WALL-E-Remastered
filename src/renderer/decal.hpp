// A separate colour pass. No edits to the original textures, depth or shadow buffers.
struct Badges {
    int icon[2]={},side[2]={},size[2]={};
    IDirect3DTexture9* tex[2]={};
    IDirect3DVertexShader9* vs=nullptr;
    IDirect3DPixelShader9* ps=nullptr;
    bool failed=false,logged[2]={};
    Badges(){
        for(int i=0;i<2;i++){
            auto option=[&](const wchar_t* name,int def,int lo,int hi){
                wchar_t field[32]={};swprintf_s(field,L"%s%d",name,i);
                int v=GetPrivateProfileIntW(L"Workshop",field,def,PREF_PATH);
                return v<lo||v>hi?def:v;
            };
            icon[i]=option(L"Decal",0,0,6);side[i]=option(L"Back",0,0,1);size[i]=option(L"Size",100,50,120);
        }
        report("Workshop selections %d %d",icon[0],icon[1]);
    }
    ~Badges(){drop(tex[0]);drop(tex[1]);drop(vs);drop(ps);}
    bool upload(Device* d,int i){
        if(!vs&&FAILED(d->CreateVertexShader(code_transfer,&vs)))return false;
        if(!ps&&FAILED(d->CreatePixelShader(code_paint,&ps)))return false;
        if(tex[i])return true;
        if(FAILED(d->CreateTexture(128,128,0,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&tex[i],nullptr)))return false;
        D3DLOCKED_RECT r={};
        if(FAILED(tex[i]->LockRect(0,&r,nullptr,0)))return false;
        const DWORD* src=palette;
        std::vector<DWORD> custom;
        if(icon[i]==6){
            wchar_t file[MAX_PATH]={};swprintf_s(file,L"%s.%d",PREF_PATH,i);
            FILE* f=nullptr;custom.resize(16384);
            bool ok=!_wfopen_s(&f,file,L"rb")&&f&&fread(custom.data(),4,16384,f)==16384;
            if(f)fclose(f);
            if(!ok){tex[i]->UnlockRect(0);return false;}
            src=custom.data();
        }else src+=(icon[i]-1)*16384;
        for(int y=0;y<128;y++)memcpy((BYTE*)r.pBits+y*r.Pitch,src+y*128,512);
        tex[i]->UnlockRect(0);
        using Filter=HRESULT(WINAPI*)(IDirect3DBaseTexture9*,const PALETTEENTRY*,UINT,DWORD);
        auto filter=(Filter)GetProcAddress(GetModuleHandleW(L"d3dx9_32.dll"),"D3DXFilterTexture");
        return filter && SUCCEEDED(filter(tex[i],nullptr,0,5));
    }
    void show(Device* d,ShadowPass& fx,D3DPRIMITIVETYPE type,INT base,UINT first,UINT vertices,UINT start,UINT n){
        if(failed||(!icon[0]&&!icon[1])||type!=D3DPT_TRIANGLELIST||base||fx.stencil||fx.volume)return;
        bool eve=n==760&&!first&&!start&&(vertices==628||vertices==613);
        int i=eve?1:0;
        if(!icon[i])return;
        if(!eve && !(side[0]?(n==364&&first==325&&vertices==483&&start==846):(n==8&&first==808&&vertices==12&&start==1938)))return;
        if(!fx.rs(D3DRS_ZWRITEENABLE)||!fx.rs(D3DRS_ZENABLE)||fx.rs(D3DRS_ALPHABLENDENABLE)||!(fx.rs(D3DRS_COLORWRITEENABLE)&7))return;
        float proj[4]={};
        if(FAILED(d->GetVertexShaderConstantF(12,proj,1))||proj[3]>=0||proj[3]<-.5f)return;
        IDirect3DVertexBuffer9* vb=nullptr;UINT offset=0,stride=0;
        if(FAILED(d->GetStreamSource(0,&vb,&offset,&stride))||!vb)return;
        D3DVERTEXBUFFER_DESC desc={};vb->GetDesc(&desc);drop(vb);
        if(offset||stride!=60||desc.Size!=(eve?(vertices==628?90600:89700):182280))return;
        if(!upload(d,i)){failed=true;report("Workshop pass unavailable");return;}
        IDirect3DStateBlock9* state=nullptr;
        if(FAILED(d->CreateStateBlock(D3DSBT_ALL,&state)))return;
        float cfg[]={side[i]?-1.f:1.f,eve?.14f:side[i]?.855f:.647f,100.f/(size[i]*(eve?.57f:.41f)),.23f};
        bool ok=SUCCEEDED(d->SetVertexShader(vs))&&SUCCEEDED(d->SetPixelShader(ps))&&SUCCEEDED(d->SetTexture(0,tex[i]))&&SUCCEEDED(d->SetVertexShaderConstantF(48,cfg,1));
        d->SetSamplerState(0,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);
        d->SetSamplerState(0,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
        d->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
        d->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);
        d->SetSamplerState(0,D3DSAMP_MIPFILTER,D3DTEXF_LINEAR);
        d->SetRenderState(D3DRS_ZWRITEENABLE,FALSE);d->SetRenderState(D3DRS_ZFUNC,D3DCMP_LESSEQUAL);
        d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
        d->SetRenderState(D3DRS_COLORWRITEENABLE,7);d->SetRenderState(D3DRS_BLENDOP,D3DBLENDOP_ADD);
        d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_DESTCOLOR);d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
        d->SetRenderState(D3DRS_STENCILWRITEMASK,0);
        UINT index=eve?912:side[i]?1539:1956;
        UINT count=eve?328:side[i]?3:2;
        // Pigment retains 58% of the lit base colour, plus a diffuse floor.
        float gain[]={.58f,0,0,0};
        ok=ok&&SUCCEEDED(d->SetPixelShaderConstantF(0,gain,1))&&SUCCEEDED(d->DrawIndexedPrimitive(type,base,first,vertices,index,count));
        gain[0]=.42f;
        d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_ONE);d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_ONE);
        ok=ok&&SUCCEEDED(d->SetPixelShaderConstantF(0,gain,1))&&SUCCEEDED(d->DrawIndexedPrimitive(type,base,first,vertices,index,count));
        state->Apply();drop(state);
        if(!logged[i]){report("Workshop draw %d side %d scale %d ok %d",i,side[i],size[i],ok);logged[i]=true;}
    }
};
