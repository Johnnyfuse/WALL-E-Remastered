    // c26 is the key light in object space. c49 is the shadow-volume vector.
    // Only change nearly overhead directional projections. Preserve local lights.
    bool picked=false;
    float worldLight[3]={};
    ULONGLONG lastLight=0;
    unsigned missing=0;
    bool sawVolume=false,alternative=false,candidate=false;
    float backup[51][4]={};
    bool captured=false,haveKey=false;
    float previousKey[3]={},previousColor[3]={};
    void lightFrame(){
        haveKey=captured;captured=false;
        if(sawVolume)missing=0;
        else if(num>=12 && missing<5)++missing;
        sawVolume=alternative=candidate=false;
    }
    void remember(){
        // The actor is shaded after the shadow quad. Carry its light in
        // world coordinates to the next frame instead of using stale constants.
        if(valid&&!alternative&&!captured){
            float a[29][4]={};
            if(SUCCEEDED(d->GetVertexShaderConstantF(14,a[14],15))){
                auto dot=[](float* u,float* v){return u[0]*v[0]+u[1]*v[1]+u[2]*v[2];};
                float len=std::sqrt(dot(a[15],a[15]));
                float energy=a[28][0]+a[28][1]+a[28][2];
                float q=dot(a[26],a[26]);
                if(len>.001f && q>.9f && q<1.1f && energy>.12f && dot(a[15],a[26])>.07f*len){
                    for(int k=0;k<3;k++){
                        previousKey[k]=dot(a[14+k],a[26])/len;
                        previousColor[k]=a[28][k];
                    }
                    captured=true;
                }
            }
        }
        if(missing<2||candidate)return;
        if(FAILED(d->GetVertexShaderConstantF(5,backup[5],24)))return;
        float* v=backup[26];
        float mag=v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
        float power=backup[28][0]+backup[28][1]+backup[28][2];
        if(power>.18f && mag>.88f && mag<1.14f){
            float* up=backup[15];float y=v[0]*up[0]+v[1]*up[1]+v[2]*up[2];
            if(y>.1f&&y<.99f)candidate=true;
        }
    }
    template<class Draw> HRESULT project(Draw fn,bool spare=false){
        float m[51][4]={};
        if(spare){
            if(!candidate)return fn();
            memcpy(m,backup,sizeof(m));m[48][1]=1;
            for(int i=0;i<3;i++)m[49][i]=-m[15][i];
        }else if(FAILED(d->GetVertexShaderConstantF(5,m[5],46)))return fn();
        auto dot3=[](const float* a,const float* b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
        if(fabsf(m[48][2])>.001f || fabsf(m[48][1])<.01f)return fn();
        float len=std::sqrt(dot3(m[49],m[49]));
        float up=std::sqrt(dot3(m[15],m[15]));
        float vertical=dot3(m[49],m[15]);
        if(len<.001f||up<.001f||fabsf(vertical)<.96f*len*up)return fn();
        if(!picked){
            bool useModel=haveKey&&!spare;
            if(useModel)for(int k=0;k<3;k++)m[28][k]=previousColor[k];
            float power=(m[28][0]+m[28][1]+m[28][2])/3.f;
            float lightLen=useModel?1.f:std::sqrt(dot3(m[26],m[26]));
            if(!(power>.04f && power<4.f && lightLen>.9f && lightLen<1.1f))return fn();
            float L[3]={};
            for(int i=0;i<3;i++)L[i]=useModel?previousKey[i]:dot3(m[14+i],m[26])/up;
            float horiz=std::sqrt(L[0]*L[0]+L[2]*L[2]);
            if(!(L[1]>.07f && L[1]<=1.1f && horiz>.025f && horiz<1.1f))return fn();
            float cool=std::clamp((m[28][2]-m[28][0])*27.f,0.f,1.f);
            float slope=std::min(horiz/L[1],1.65f)*(1-.72f*cool);
            float scale=1/std::sqrt(1+slope*slope);
            float goal[3]={L[0]*slope*scale/horiz,scale,L[2]*slope*scale/horiz};
            auto now=GetTickCount64();auto dt=now-lastLight;lastLight=now;
            float mix=dt>300?1.f:std::clamp(1.f-std::exp(-float(dt)/130.f),.035f,.55f);
            for(int k=0;k<3;k++)worldLight[k]+=(goal[k]-worldLight[k])*mix;
            float norm=std::sqrt(dot3(worldLight,worldLight));
            if(!(norm>.001f))return fn();
            for(auto& x:worldLight)x/=norm;
            params[12]=dot3(m[5],worldLight);
            params[13]=-dot3(m[6],worldLight);
            params[14]=dot3(m[7],worldLight);
            params[15]=std::clamp(power*2.f,0.f,1.f)*(.24f-.11f*cool);
            picked=true;
            if(frames==0||frames==150||frames==400)report("Scene light %.3f %.3f %.3f slope %.3f contact %.3f model=%d",L[0],L[1],L[2],slope,params[15],useModel);
        }
        if(spare)return fn();
        float replacement[4]={0,0,0,m[49][3]};
        for(int k=0;k<3;k++)for(int a=0;a<3;a++)
            replacement[k]+=worldLight[a]*m[14+a][k];
        float length=std::sqrt(dot3(replacement,replacement));
        if(!(length>.0001f))return fn();
        for(int k=0;k<3;k++)replacement[k]*=(vertical<0?-len:len)/length;
        if(FAILED(d->SetVertexShaderConstantF(49,replacement,1)))return fn();
        HRESULT hr=fn();d->SetVertexShaderConstantF(49,m[49],1);
        return hr;
    }
