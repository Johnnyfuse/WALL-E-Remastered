    IDirect3DPixelShader9* hazePS=nullptr,*airPS=nullptr;
    bool airOff=false;
    unsigned airCount=0,airFrames=0;
    float solarMix=0;
    ULONGLONG airTime=0;
    void clearAir(){
        drop(hazePS);drop(airPS);airOff=false;airCount=airFrames=0;solarMix=0;airTime=0;
    }
    void scatter(IDirect3DSurface9* color){
        float controls[11][4]={};
        float indoors=0;
        for(unsigned i=0;i<lights.live;i++){
            const auto& q=lights.active[i];
            if(q.kind==3||q.kind==6||q.kind==7)indoors=std::max(indoors,q.strength);
        }
        for(unsigned i=0;i<airCount;i++){
            const auto& q=lights.active[lights.packed[i]];
            if(q.kind==3||q.kind==6||q.kind==7)indoors=std::max(indoors,q.strength);
            float len=std::sqrt(LampSet::dot(q.axis,q.axis));
            if(len>.001f&&std::isfinite(len)){
                for(int j=0;j<3;j++)controls[i][j]=LampSet::dot(q.axis,view[j])*(j==1?-1.f:1.f)/len;
                controls[i][3]=q.kind==6?.62f:.77f;
            }
        }
        // Suppress the directional dust term under ship lights and artificial roofs.
        const bool atlas=!maps.off&&maps.f.draws;
        const bool sun=atlas&&!maps.f.neutral;
        const float tilt=std::clamp((.985f+maps.f.axis[2][1])*4.6f,0.f,1.f);
        float goal=tilt*(1-indoors);
        const auto now=GetTickCount64();
        solarMix+=(goal-solarMix)*(now-airTime>250?1.f:1.f-std::exp(-float(now-airTime)/120.f));
        airTime=now;
        float* air=controls[10];
        air[0]=sun?solarMix:0;air[1]=float(airCount);air[2]=0;air[3]=atlas&&maps.f.point?1.f:0.f;
        if(air[0]<.001f&&!airCount)return;
        int error=0;
        if(!airPS&&(FAILED(d->CreatePixelShader(code_airTrace,&hazePS))||
                   FAILED(d->CreatePixelShader(code_airResolve,&airPS))))error=1;
        if(!error&&(FAILED(d->SetPixelShaderConstantF(0,params,4))||
           FAILED(d->SetPixelShaderConstantF(38,controls[0],11))||
           FAILED(d->SetTexture(0,zTex))||!quad(raw.surface,hazePS,nullptr)))error=2;
#ifdef QA_PATH
        if(!error&&frames==390){
            IDirect3DSurface9* sample=nullptr;
            if(SUCCEEDED(d->CreateRenderTarget(w,h,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&sample,nullptr))){
                air[2]=5;d->SetPixelShaderConstantF(48,air,1);
                d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_ONE);d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_ZERO);
                if(quad(sample,airPS,raw.texture,true)){
                    auto previous=target;target=sample;dump(L"light");target=previous;
                }
                drop(sample);air[2]=0;d->SetPixelShaderConstantF(48,air,1);
            }
        }
#endif
        if(!error&&(FAILED(d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_ONE))||
           FAILED(d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA))||
           FAILED(d->SetRenderState(D3DRS_BLENDOP,D3DBLENDOP_ADD))||
           !quad(color,airPS,raw.texture,true)))error=3;
        if(error){airOff=true;report("Air fallback %d",error);}
        else if(++airFrames==1||frames==120||frames==390)
            report("Air OK frame %u sunlight %.3f lamps %u cube %.0f",frames,air[0],airCount,air[3]);
    }
