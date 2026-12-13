#include <cmath>
#include <algorithm>
// The game's luminous draws often come after the opaque pass. Track positions
// in world coordinates, then reproject using the CURRENT view on the next frame.
struct LampSet {
    struct Lamp {float p[3],radius,rgb[3],strength;unsigned kind;float axis[3];};
    Lamp pending[96]={},active[96]={};
    unsigned count=0,live=0,packed[10]={};
    ULONGLONG last=0;
    bool available=true;
    static float dot(const float* a,const float* b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
    static float delta(const float* a,const float* b){
        float x=a[0]-b[0],y=a[1]-b[1],z=a[2]-b[2];return x*x+y*y+z*z;
    }
    void advance(){
        ULONGLONG now=GetTickCount64();
        if(now-last>350)live=0;
        float dt=std::clamp(float(now-last),4.f,100.f);last=now;
        bool seen[96]={};
        for(unsigned i=0;i<count;i++){
            auto& q=pending[i];unsigned j=live;
            float best=.22f*.22f;
            for(unsigned k=0;k<live;k++)if(!seen[k]&&active[k].kind==q.kind){
                float dist=delta(q.p,active[k].p);
                if(dist<best){best=dist;j=k;}
            }
            if(j>=96)continue;
            float old=j==live?0.f:active[j].strength;
            if(j==live)++live;
            active[j]=q;active[j].strength=old+(1.f-old)*(1.f-std::exp(-dt/65.f));seen[j]=true;
        }
        unsigned out=0;
        for(unsigned k=0;k<live;k++){
            if(!seen[k]){
                unsigned kind=active[k].kind;
                float fade=(kind==1||kind==3||kind==6||kind==7)?172.f:55.f;
                active[k].strength*=std::exp(-dt/fade);
            }
            if(active[k].strength>.015f)active[out++]=active[k];
        }
        live=out;count=0;
    }
    void observe(Device* d,UINT n,bool glow,IDirect3DSurface9* target){
        if(count>=96||!available)return;
        IDirect3DBaseTexture9* base=nullptr;
        if(FAILED(d->GetTexture(0,&base))||!base)return;
        unsigned id=0;
        if(base->GetType()==D3DRTYPE_TEXTURE){
            static const GUID slot={0x874672d4,0x34cc,0x470b,{0xb2,0x49,0x96,0x71,0x10,0xb4,0x87,0x56}};
            DWORD bytes=sizeof(id);
            if(FAILED(base->GetPrivateData(slot,&id,&bytes))){
                auto t=static_cast<IDirect3DTexture9*>(base);
                D3DSURFACE_DESC desc={};
                if(SUCCEEDED(t->GetLevelDesc(0,&desc)) && desc.Pool==D3DPOOL_MANAGED&&!desc.Usage &&
                  (desc.Format==D3DFMT_DXT1||desc.Format==D3DFMT_DXT5)&&desc.Width==desc.Height&&desc.Width<=1024)
                    id=texId(t,desc);
                base->SetPrivateData(slot,&id,sizeof(id),0);
            }
        }
        drop(base);
        int kind=0;
        if(glow && n==2 && id==0x60c62551)kind=1; // amber gate signal
        if(glow && n==8 && id==0xf1119cf4)kind=2; // blue pickups
        if(glow && n==2 && id==0xeff36377)kind=3; // luminous strips
        if(!glow && n==48 && id==0xd30a1f30)kind=4; // access console
        if(glow && n==44 && id==0x4435dc4a)kind=5;
        if(glow && n==8 && id==0x876e54e8)kind=6;
        if(!glow && n==2 && (id==0x10873f16||id==0x6315df21))kind=7;
        if(!kind)return;
        IDirect3DSurface9* rt=nullptr;d->GetRenderTarget(0,&rt);bool main=rt==target;drop(rt);
        if(!main)return;
        float m[54][4]={};
        if(FAILED(d->GetVertexShaderConstantF(9,m[9],14))||m[12][3]<-.5f||m[12][3]>=0)return;
        Lamp q={};q.kind=kind;
        float shift[3]={};
        if(kind==1){
            if(FAILED(d->GetVertexShaderConstantF(51,m[51],3))||fabsf(m[51][3]-1.f)>.002f||m[21][0]<.4f)return;
            memcpy(shift,m[51],sizeof(shift));
            q.radius=7.2f;q.rgb[0]=1.20f;q.rgb[1]=.345f;q.rgb[2]=.055f;
        }else if(kind==2){
            if(m[22][2]<.1f)return;
            q.radius=2.95f;q.rgb[0]=.045f;q.rgb[1]=.31f;q.rgb[2]=.82f;
        }else if(kind==3){
            if(m[21][0]<.2f)return;
            shift[2]=.38f;
            q.radius=5.8f;q.rgb[0]=.24f;q.rgb[1]=.375f;q.rgb[2]=.56f;
        }else if(kind==5){
            shift[1]=.52f;q.radius=4.3f;
            q.rgb[0]=1.04f;q.rgb[1]=.27f;q.rgb[2]=.038f;
        }else if(kind==6){
            // Hanging lights along the sloping conveyor use a scaled matrix.
            if(m[21][0]<.1f)return;
            shift[1]=.19f;q.radius=21.f;
            q.rgb[0]=1.1f;q.rgb[1]=.42f;q.rgb[2]=.12f;
        }else if(kind==7){
            if(m[22][0]<.78f||m[22][1]<.78f)return;
            shift[2]=.14f;q.radius=9.f;
            q.rgb[0]=.33f;q.rgb[1]=.5f;q.rgb[2]=.66f;
        }else{
            if(m[22][0]<.22f)return;
            shift[1]=1.94f;shift[2]=.6f;
            q.radius=4.9f;q.rgb[0]=1.12f;q.rgb[1]=.085f+.18f*m[22][1];q.rgb[2]=.06f+.12f*m[22][2];
        }
        for(int k=0;k<3;k++){
            // The luminous quad faces along its local +Z axis.
            q.axis[k]=(kind==3||kind==7)?m[14+k][2]:(kind==6&&k==1?-1.f:0.f);
            q.p[k]=m[9][k]+m[14+k][3]+dot(m[14+k],shift);
            if(!(fabsf(q.p[k])<50000))return;
        }
        if(!(delta(q.p,m[9])<60*60))return;
        for(unsigned i=0;i<count;i++)if(kind==pending[i].kind&&delta(q.p,pending[i].p)<.06f)return;
        pending[count++]=q;
    }
    unsigned pack(float* out,const float view[5][4],float sx,float sy,UINT frame){
        struct Pick {float score,viewPos[3];unsigned index;};
        Pick picks[96]={};unsigned size=0;
        for(unsigned i=0;i<live;i++){
            const Lamp& q=active[i];
            float diff[3]={};for(int k=0;k<3;k++)diff[k]=q.p[k]-view[4][k];
            float dist=dot(diff,diff);
            if(!(dist<55*55))continue;
            Pick t={};t.index=i;
            for(int k=0;k<3;k++)t.viewPos[k]=dot(diff,view[k]);
            t.viewPos[1]=-t.viewPos[1];
            float z=t.viewPos[2],r=q.radius;
            if(z<-r||fabsf(t.viewPos[0])>sx*z+r*(1+sx)||fabsf(t.viewPos[1])>sy*z+r*(1+sy))continue;
            t.score=q.strength*(r+.7f)/(1+dist);
            if(std::isfinite(t.score))picks[size++]=t;
        }
        std::sort(picks,picks+size,[](const Pick& a,const Pick& b){return a.score>b.score;});
        unsigned used=std::min(10u,size);
        for(unsigned i=0;i<used;i++){
            auto& t=picks[i];packed[i]=t.index;auto& q=active[t.index];float* v=out+i*8;
            memcpy(v,t.viewPos,12);v[3]=q.radius;
            float fade=q.strength*std::clamp((55.f-std::sqrt(dot(v,v)))/14.f,0.f,1.f);
            if(size>10 && picks[10].score>0)fade*=std::clamp(0.7f+(t.score/picks[10].score-1)*2,0.f,1.f);
            for(int k=0;k<3;k++)v[4+k]=q.rgb[k]*fade;
            v[7]=float(q.kind);
            if(frame==390||frame==240)report("Emitter %u view %.2f %.2f %.2f R %.2f intensity %.2f",q.kind,v[0],v[1],v[2],v[3],fade);
        }
        return used;
    }
};

