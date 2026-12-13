// Left half: orthographic sunlight. Right half: one or two groups of
// 3 x 2 cube faces. Dimensions are shared with the shaders via c30.
struct ShadowAtlas {
    struct Depth {
        IDirect3DTexture9* tex=nullptr;
        IDirect3DSurface9* surface=nullptr;
        void clear(){drop(surface);drop(tex);}
        bool make(Device* d,UINT size){
            return SUCCEEDED(d->CreateTexture(2*size,size,1,D3DUSAGE_DEPTHSTENCIL,(D3DFORMAT)MAKEFOURCC('I','N','T','Z'),D3DPOOL_DEFAULT,&tex,nullptr))
                && SUCCEEDED(tex->GetSurfaceLevel(0,&surface));
        }
    } current,history;
    IDirect3DSurface9* blank=nullptr;
    IDirect3DPixelShader9* flat=nullptr;
    UINT size=1024,faceSize=320;
    struct Emitter {
        float light[3]={},radius=0;
        unsigned kind=0;
        int index=-1;
    };
    struct Frame {
        float axis[3][3]={},anchor[3]={};
        Emitter bulbs[2];
        bool sun=false,neutral=false;
        unsigned point=0;
        ULONGLONG time=0;
        unsigned draws=0;
    } f,old;
    bool off=false,started=false;
    ULONGLONG snapshot=0;
    Emitter previous[2];
    using L=LampSet;
    void release(){
        current.clear();history.clear();drop(blank);drop(flat);
        off=started=false;old=f=Frame{};snapshot=0;previous[0]=previous[1]=Emitter{};size=1024;faceSize=320;
    }
    void endFrame(){
        if(started&&f.point&&f.draws>0&&f.time-snapshot>=330 && !off){
            std::swap(current,history);old=f;snapshot=f.time;
        }
        started=false;f=Frame{};
    }
    void fail(const char* where){
        if(!off)report("Map fallback %s",where);
        off=true;
    }
    bool allocate(Device* d,UINT side){
        size=side;faceSize=side==2048?512:320;
        if(current.make(d,size)&&history.make(d,size)&&
           SUCCEEDED(d->CreateRenderTarget(2*size,size,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&blank,nullptr))){
            report("Shadow atlas sun=%u face=%u slots=%u PCSS=%d",size,faceSize,size==2048?2:1,prefs.shadowTier>0);
            return true;
        }
        current.clear();history.clear();drop(blank);
        return false;
    }
    bool setup(Device* d){
        if(blank)return true;
        if(FAILED(d->CreatePixelShader(code_solidDepth,&flat)))return false;
        D3DCAPS9 caps={};
        if(prefs.shadowTier>=2 && SUCCEEDED(d->GetDeviceCaps(&caps)) &&
           caps.MaxTextureWidth>=4096 && caps.MaxTextureHeight>=2048 && allocate(d,2048))return true;
        return allocate(d,1024);
    }
    void begin(const float v[9][4],const float* light,ULONGLONG last,L& lights){
        started=true;f.time=GetTickCount64();
        f.sun=f.time-last<220 && L::dot(light,light)>.96f;
        // A weak overhead projection covers opaque scenes without a usable
        // key light. Do not replace a game volume or alter the colour there.
        const float overhead[3]={.24f,.96f,.14422205f};
        if(!f.sun){light=overhead;f.sun=true;f.neutral=true;}
        if(f.sun){
            float inv=1.f/std::max(.00001f,std::sqrt(light[0]*light[0]+light[2]*light[2]));
            auto& a=f.axis;
            a[0][0]=light[2]*inv;a[0][2]=-light[0]*inv;
            for(int k=0;k<3;k++)a[2][k]=-light[k];
            for(int k=0;k<3;k++){
                int i=(k+1)%3,j=(k+2)%3;
                a[1][k]=a[0][i]*a[2][j]-a[0][j]*a[2][i];
            }
            for(int k=0;k<3;k++)f.anchor[k]=v[4][k]+v[2][k]*14.f;
            for(int j=0;j<2;j++){
                float c=L::dot(f.anchor,a[j]),scale=size/40.f,snap=std::round(c*scale)/scale-c;
                for(int k=0;k<3;k++)f.anchor[k]+=snap*a[j][k];
            }
        }
        // Keep both preferred emitters stable as the camera moves. Use the
        // same frustum and distance ranking as LampSet::pack.
        float best[2]={};
        unsigned limit=size==2048?2:1;
        if(lights.available && prefs.lamps>0)for(unsigned i=0;i<lights.live;i++){
            auto& q=lights.active[i];
            if(q.strength<.28f)continue;
            float dist=L::delta(q.p,v[4]);
            if(dist>=55*55)continue;
            float rel[3];for(int k=0;k<3;k++)rel[k]=q.p[k]-v[4][k];
            float z=L::dot(v[2],rel);
            if(z<-q.radius||fabsf(L::dot(v[0],rel))>(z+q.radius)/v[5][0]+q.radius||
                fabsf(L::dot(v[1],rel))>(z+q.radius)/v[6][1]+q.radius)continue;
            float score=(q.radius+.7f)*q.strength/(dist+1);
            for(auto& prev:previous)
                if(prev.index>=0 && q.kind==prev.kind && L::delta(q.p,prev.light)<.01f){score*=1.25f;break;}
            if(!(score>best[limit-1]))continue;
            unsigned slot=score>best[0]?0:1;
            if(!slot && limit==2){best[1]=best[0];f.bulbs[1]=f.bulbs[0];}
            auto& e=f.bulbs[slot];
            e.index=int(i);e.kind=q.kind;e.radius=q.radius;memcpy(e.light,q.p,12);
            best[slot]=score;
        }
        for(unsigned i=0;i<2;i++){
            previous[i]=f.bulbs[i];
            if(f.bulbs[i].index>=0)++f.point;
        }
    }
    template<class Draw> void cast(Device* d,Draw fn,IDirect3DSurface9* color,IDirect3DSurface9* depth,
                  const D3DVIEWPORT9& vp,const float* key,ULONGLONG last,L& lights,bool volumeShaded){
        if(off)return;
        float orig[9][4]={};
        if(FAILED(d->GetVertexShaderConstantF(5,orig[0],9)) || orig[8][2]!=1.f ||
           !(orig[5][0]>.1f&&orig[6][1]>.1f&&orig[7][2]>=.999f))return;
        if(!setup(d)){fail("resources");return;}
        if(!started)begin(orig,key,last,lights);
        // Actors drawn after the game's volume resolve already cast a soft
        // directional shadow. Keep them in the lamp projections only.
        bool drawSun=f.sun&&!volumeShaded;
        if(!drawSun&&!f.point)return;
        DWORD cull=0,alpha=0,func=0,scissor=0;
        d->GetRenderState(D3DRS_CULLMODE,&cull);d->GetRenderState(D3DRS_ALPHATESTENABLE,&alpha);
        d->GetRenderState(D3DRS_ZFUNC,&func);d->GetRenderState(D3DRS_SCISSORTESTENABLE,&scissor);
        IDirect3DPixelShader9* ps=nullptr;
        if(!alpha&&FAILED(d->GetPixelShader(&ps)))return;
        bool ok=SUCCEEDED(d->SetDepthStencilSurface(nullptr))&&SUCCEEDED(d->SetRenderTarget(0,blank))
             && SUCCEEDED(d->SetDepthStencilSurface(current.surface));
        d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
        d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);d->SetRenderState(D3DRS_ZFUNC,D3DCMP_LESSEQUAL);
        if(!alpha && FAILED(d->SetPixelShader(flat)))ok=false;
        if(ok&&!f.draws){
            D3DVIEWPORT9 full={0,0,2*size,size,0,1};
            ok=SUCCEEDED(d->SetViewport(&full))&&SUCCEEDED(d->Clear(0,nullptr,D3DCLEAR_ZBUFFER,0,1,0));
        }
        for(int pass=drawSun?-1:0;ok&&pass<int(f.point)*6;pass++){
            int slot=pass/6,face=pass%6;
            const auto& bulb=f.bulbs[slot];
            float m[9][4]={};D3DVIEWPORT9 box={0,0,size,size,0,1};
            m[3][3]=1;memcpy(m[4],orig[4],16);
            const float* center=face<0?f.anchor:bulb.light;
            if(face<0){
                for(int k=0;k<3;k++)memcpy(m[k],f.axis[k],12);
                m[5][0]=m[6][1]=.05f;m[7][2]=1.f/88.f;m[7][3]=.5f;m[8][3]=1;
            }else{
                int axis=face/2;
                box.X=size+axis*faceSize;box.Y=(2*slot+face%2)*faceSize;box.Width=box.Height=faceSize;
                m[0][axis==0?2:0]=1;m[1][axis==1?2:1]=1;m[2][axis]=face%2?-1.f:1.f;
                float a=bulb.radius/(bulb.radius-.23f);
                m[5][0]=m[6][1]=1;m[7][2]=a;m[7][3]=-.23f*a;m[8][2]=1;
            }
            for(int k=0;k<3;k++)m[k][3]=L::dot(m[k],orig[4])-L::dot(m[k],center);
            ok=SUCCEEDED(d->SetViewport(&box))&&SUCCEEDED(d->SetVertexShaderConstantF(5,m[0],9))&&SUCCEEDED(fn());
        }
        if(!alpha){d->SetPixelShader(ps);drop(ps);}
        d->SetVertexShaderConstantF(5,orig[0],9);
        d->SetRenderState(D3DRS_CULLMODE,cull);d->SetRenderState(D3DRS_ZFUNC,func);
        d->SetRenderState(D3DRS_SCISSORTESTENABLE,scissor);
        d->SetDepthStencilSurface(nullptr);d->SetRenderTarget(0,color);d->SetDepthStencilSurface(depth);d->SetViewport(&vp);
        if(!ok)fail("caster");else ++f.draws;
    }
    void bind(Device* d,const float v[5][4],UINT frame){
        float b[7][4]={};
        b[6][1]=1.f/size;b[6][2]=float(faceSize);b[6][3]=prefs.shadowTier>0?1.f:0.f;
        if(!off&&f.draws){
            for(int i=0;i<3;i++){
                for(int k=0;k<3;k++){
                    b[i][k]=L::dot(v[k],f.axis[i])*(k==1?-1.f:1.f);
                    b[i+3][k]=v[k][i]*(k==1?-1.f:1.f);
                }
                b[i][3]=L::dot(v[4],f.axis[i])-L::dot(f.anchor,f.axis[i]);
            }
            b[6][0]=f.neutral?.60f:1.f;
            for(int s=2;s<=3;s++){
                d->SetSamplerState(s,D3DSAMP_MINFILTER,D3DTEXF_POINT);d->SetSamplerState(s,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
                d->SetSamplerState(s,D3DSAMP_MIPFILTER,D3DTEXF_NONE);d->SetSamplerState(s,D3DSAMP_SRGBTEXTURE,FALSE);
                d->SetSamplerState(s,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);d->SetSamplerState(s,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
                if(FAILED(d->SetTexture(s,s==2?current.tex:history.tex)))fail("sampler");
            }
            if(frame==120||frame==300||frame==390)report("Atlas %u draws=%u sun=%d points=%u kinds=%u,%u",frame,f.draws,f.neutral?2:1,f.point,f.bulbs[0].kind,f.bulbs[1].kind);
        }
        if(off)b[6][0]=0;
        d->SetPixelShaderConstantF(24,b[0],7);
    }
    void select(Device* d,const L& lights,unsigned count,bool test,UINT frame){
        // xy and zw contain packed light index and history weight.
        // Reject history on slot changes, even for two identical lamps.
        float data[]={-1.f,0.f,-1.f,0.f};
        if(!off&&f.draws&&!test)for(unsigned slot=0;slot<f.point;slot++){
            const auto &e=f.bulbs[slot],&prior=old.bulbs[slot];
            for(unsigned i=0;i<count;i++)if(int(lights.packed[i])==e.index)data[2*slot]=float(i);
            if(slot<old.point && prior.kind==e.kind && prior.radius==e.radius &&
               L::delta(prior.light,e.light)<.0004f && f.time-old.time<440)
                data[2*slot+1]=std::clamp((440.f-float(f.time-old.time))*.008f,0.f,1.f);
        }
        if(frame==120||frame==390)report("Shadow slots frame=%u lights=%.0f,%.0f",frame,data[0],data[2]);
        d->SetPixelShaderConstantF(31,data,1);
    }
};
