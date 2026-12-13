    FILE* file=nullptr;
    unsigned long long bytesUsed=0;
    unsigned tick=0;
    static const SurfaceInfo* locate(unsigned id){
        const auto it=std::lower_bound(std::begin(bank),std::end(bank),id,
            [](const SurfaceInfo& info,unsigned v){return info.id<v;});
        return it!=std::end(bank)&&it->id==id?it:nullptr;
    }
    bool load(Material& dst,const SurfaceInfo& s){
        if(!file && (_wfopen_s(&file,SURFACE_PATH,L"rb")||!file))return false;
        const unsigned plane=s.dim*s.dim*4, bytes=plane*2;
        if(fseek(file,s.offset,SEEK_SET))return false;
        std::vector<DWORD> rgba(bytes/4);
        if(fread(rgba.data(),1,bytes,file)!=bytes||fp(rgba.data(),bytes)!=s.check)return false;
        const bool usePBR=prefs.pbr>0 && !(s.flags&1);
        const unsigned cost=(usePBR?bytes:plane)*4/3;
        while(bytesUsed+cost>112ull*1024*1024){
            auto cold=cache.end();
            for(auto i=cache.begin();i!=cache.end();i++)
                if(i->second.tex && (cold==cache.end()||i->second.stamp<cold->second.stamp))cold=i;
            if(cold==cache.end())break;
            bytesUsed-=cold->second.size;retire(cold->second);drop(cold->second.tex);drop(cold->second.orm);cache.erase(cold);
        }
        using Mips=HRESULT(WINAPI *)(IDirect3DBaseTexture9*,const PALETTEENTRY*,UINT,DWORD);
        auto mips=(Mips)GetProcAddress(GetModuleHandleW(L"d3dx9_32.dll"),"D3DXFilterTexture");
        auto upload=[&](IDirect3DTexture9*& map,const DWORD* pixels){
            if(!mips||FAILED(d->CreateTexture(s.dim,s.dim,0,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&map,nullptr)))return false;
            D3DLOCKED_RECT lock={};
            if(FAILED(map->LockRect(0,&lock,nullptr,0))){drop(map);return false;}
            for(UINT y=0;y<s.dim;y++)memcpy((BYTE*)lock.pBits+y*lock.Pitch,pixels+y*s.dim,s.dim*4);
            map->UnlockRect(0);
            if(FAILED(mips(map,nullptr,0,5))){drop(map);return false;}
            return true;
        };
        if(!upload(dst.tex,rgba.data()))return false;
        if(usePBR&&!upload(dst.orm,rgba.data()+plane/4))report("PBR upload failure %08x; original relief retained",s.id);
        if(!(s.flags&1)&&s.dim>=16&&s.dim<=512&&(s.format==1||s.format==5)){
            dst.hdId=s.id;dst.hdDim=s.dim;
        }
        dst.size=cost;bytesUsed+=cost;
        memcpy(dst.controls,s.values,sizeof(dst.controls));
        dst.controls[0]*=prefs.relief;
        dst.controls[1]*=prefs.relief;
        dst.controls[4]*=prefs.relief;
        return true;
    }
    Material* find(IDirect3DTexture9* t){
        unsigned id=0;DWORD bytes=sizeof(id);
        if(FAILED(t->GetPrivateData(key,&id,&bytes))){
            id=0;
            D3DSURFACE_DESC desc={};t->GetLevelDesc(0,&desc);
            if(desc.Pool==D3DPOOL_MANAGED && desc.Width==desc.Height && desc.Width>=4 && desc.Width<=1024 &&
               !desc.Usage && (desc.Format==D3DFMT_DXT1||desc.Format==D3DFMT_DXT5||desc.Format==D3DFMT_A1R5G5B5||desc.Format==D3DFMT_A8R8G8B8)){
                unsigned hash=texId(t,desc);
                const auto* item=locate(hash);
                unsigned fmt=desc.Format==D3DFMT_DXT1?1:desc.Format==D3DFMT_DXT5?5:desc.Format==D3DFMT_A1R5G5B5?16:32;
                if(item&&item->dim==desc.Width&&item->format==fmt) id=hash;
                else report("Unmatched diffuse %08x %ux%u fmt%u",hash,desc.Width,desc.Height,fmt);
            }
            t->SetPrivateData(key,&id,sizeof(id),0);
        }
        if(!id)return nullptr;
        auto it=cache.find(id);
        if(it==cache.end()){
            const auto* s=locate(id);if(!s)return nullptr;
            auto& dst=cache[id];bool ok=load(dst,*s);
            report("Bank %08x %u loaded=%d pbr=%d",id,s->dim,ok,dst.orm!=nullptr);
            it=cache.find(id);
        }
        it->second.stamp=++tick;
        return it->second.tex?&it->second:nullptr;
    }
