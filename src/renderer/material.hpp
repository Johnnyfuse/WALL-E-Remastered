#include "mipmaps.hpp"
#include "material.inc"
#include "pom.inc"
#include <algorithm>
#include <vector>
#include <map>
#include "bank.inc"
static const GUID key={0x9d59c374,0x4837,0x48fc,{0x8d,0x31,0x74,0xa9,0xb1,0xa6,0x2a,0x71}};
struct Relief {
    Device* d;
    struct Material {IDirect3DTexture9* tex=nullptr,*orm=nullptr;float controls[8]={};unsigned size=0,stamp=0;
        IDirect3DTexture9* hd=nullptr;
        unsigned hdId=0,hdDim=0,hdCost=0,hdTime=0,retry=0;};
    std::map<unsigned,Material> cache;
    std::map<IDirect3DPixelShader9*,int> types;
    IDirect3DPixelShader9* programs[8]={};
    // Keep the original programs available for vertex-colour draws,
    // neutral maps and older drivers that reject long ps_2_a programs.
    struct Parallax {
        IDirect3DPixelShader9* shader[14]={};
        unsigned hits=0;
        bool available=false;
        void reset(){
            for(auto& p:shader)drop(p);
            available=false;hits=0;
        }
        void init(Device* d,const DWORD* const* code,int steps){
            for(int i=0;i<14;i++)if(code[i]&&FAILED(d->CreatePixelShader(code[i],&shader[i]))){
                report("POM %d skipped, unsupported shader %d",steps,i);
                reset();return;
            }
            available=true;
        }
    } coarse,deep;
    void initParallax(){
        if(!prefs.materialTier||prefs.relief<=0)return;
        const DWORD* four[]={pom4_0,pom4_1,pom4_2,pom4_3,pom4_4,nullptr,pom4_6,nullptr,
                            pom4_8,pom4_9,pom4_10,pom4_11,pom4_12,nullptr};
        const DWORD* eight[]={pom8_0,pom8_1,pom8_2,pom8_3,nullptr,nullptr,pom8_6,nullptr,
                             pom8_8,pom8_9,pom8_10,pom8_11,nullptr,nullptr};
        coarse.init(d,four,4);
        if(prefs.materialTier>=2)deep.init(d,eight,8);
        report("POM ready tier=%u four=%d eight=%d",prefs.materialTier,coarse.available,deep.available);
    }
    bool ready=false,failed=false;
    unsigned hits=0,pbrHits=0;
    explicit Relief(Device* device):d(device){}
    ~Relief(){reset();}
    void reset(){
        if(file){fclose(file);file=nullptr;}bytesUsed=0;tick=0;sharedVariants.clear();
        for(auto& it:cache){retire(it.second);drop(it.second.tex);drop(it.second.orm);}
        for(auto& it:types)it.first->Release();
        coarse.reset();deep.reset();resetHD();drop(grain);cache.clear();types.clear();for(auto& p:programs)drop(p);
        ready=failed=false;hits=pbrHits=0;
    }
    #include "grain.hpp"
    bool init(){
        if(ready||failed)return ready;
        const DWORD* codes[]={surface0,surface1,surface2,surface3,surface4,surface5,surface6,surface7};
        for(int i=0;i<8;i++)if(FAILED(d->CreatePixelShader(codes[i],&programs[i]))){
            failed=true;report("Relief disabled, unsupported shader %d",i);return false;
        }
        if(!micro()){failed=true;report("Grain texture unavailable");return false;}
        initParallax();
        return ready=true;
    }
    int identify(IDirect3DPixelShader9* ps){
        auto f=types.find(ps);if(f!=types.end())return f->second;
        UINT size=0;if(FAILED(ps->GetFunction(nullptr,&size))||size>65536||!size||size%4)return -1;
        std::vector<DWORD> data(size/4);
        if(FAILED(ps->GetFunction(data.data(),&size)))return -1;
        unsigned hash=fp(data.data(),size);
        const unsigned keys[]={0xaa26945a,0x212f3d06,0x9188ca2a,0x67485b93,0x476c40db,0xed672e2b};
        int index=-1;for(int i=0;i<6;i++)if(hash==keys[i])index=i;
        if(index<0 && types.size()<128)report("Other shader %08x",hash);
#ifdef QA_PATH
        if(index<0 && types.size()<128){
            wchar_t path[MAX_PATH]={};swprintf_s(path,L"%s%08x.txt",QA_PATH,hash);
            using Txt=HRESULT(WINAPI *)(const DWORD*,BOOL,LPCSTR,void**);
            auto dis=(Txt)GetProcAddress(GetModuleHandleW(L"d3dx9_32.dll"),"D3DXDisassembleShader");
            struct Buf: IUnknown {virtual void* STDMETHODCALLTYPE Data()=0;virtual DWORD STDMETHODCALLTYPE Len()=0;};
            Buf* b=nullptr;
            if(dis && SUCCEEDED(dis(data.data(),FALSE,nullptr,(void**)&b)) && b){
                FILE* f=nullptr;if(!_wfopen_s(&f,path,L"wb")&&f){fwrite(b->Data(),1,b->Len(),f);fclose(f);}drop(b);
            }
        }
#endif
        if(types.size()<128){ps->AddRef();types.emplace(ps,index);}
        return index;
    }
    static float sat(float a){return std::clamp(a,0.f,1.f);}
    static unsigned byteVal(float v){return (unsigned)(sat(v)*255.f+.5f);}
    #include "hd.hpp"
    #include "loader.hpp"
    template<class Draw> HRESULT draw(Draw fn,bool mirror=false,bool terrain=false){
        if(!init())return fn();
        IDirect3DPixelShader9* ps=nullptr;
        if(FAILED(d->GetPixelShader(&ps))||!ps)return fn();
        int variant=identify(ps);
        IDirect3DBaseTexture9 *t=nullptr,*old=nullptr;
        Material* m=nullptr;
        if(variant<0){drop(ps);return fn();}
        if(SUCCEEDED(d->GetTexture(0,&t))&&t&&t->GetType()==D3DRTYPE_TEXTURE)
            m=find(static_cast<IDirect3DTexture9*>(t));
        drop(t);
        if(!m){drop(ps);return fn();}
        ColorSlot color;
        const bool useHD=!mirror&&bindHD(*m,color);
        if(!mirror&&prefs.relief==0&&prefs.pbr==0&&!useHD){drop(ps);return fn();}
        // Choose before remapping the mirrored draw to the normal pass.
        // Variant 4 combines a light map and environment map and has a
        // smaller constant budget. Both passes must use the same hit UV.
        Parallax* pom=nullptr;
        if(variant<5 && m->controls[0]>0 && m->controls[2]<=1.f/64){
            if(deep.available && variant!=4 && m->controls[2]<=1.f/128)pom=&deep;
            else if(coarse.available)pom=&coarse;
        }
        float prev[8]={};IDirect3DBaseTexture9* detail=nullptr,*oldOrm=nullptr;
        float settings[8]; memcpy(settings,m->controls,sizeof(settings));
        settings[7]=m->orm?prefs.pbr:0.f;
        if(FAILED(d->GetTexture(13,&oldOrm))||FAILED(d->GetTexture(15,&old))||FAILED(d->GetTexture(14,&detail))||FAILED(d->GetPixelShaderConstantF(30,prev,2))){drop(oldOrm);drop(detail);drop(old);drop(ps);return fn();}
        static const D3DSAMPLERSTATETYPE states[]={D3DSAMP_ADDRESSU,D3DSAMP_ADDRESSV,D3DSAMP_MAGFILTER,D3DSAMP_MINFILTER,D3DSAMP_MIPFILTER,D3DSAMP_SRGBTEXTURE};
        DWORD saved[18]={},values[6]={1,1,2,2,2,0};
        for(int i=0;i<2;i++)d->GetSamplerState(0,states[i],&values[i]);
        for(int i=0;i<6;i++){d->GetSamplerState(15,states[i],&saved[i]);d->SetSamplerState(15,states[i],values[i]);}
        for(int i=0;i<6;i++){d->GetSamplerState(13,states[i],&saved[12+i]);d->SetSamplerState(13,states[i],values[i]);}
        values[0]=values[1]=D3DTADDRESS_WRAP;
        for(int i=0;i<6;i++){d->GetSamplerState(14,states[i],&saved[6+i]);d->SetSamplerState(14,states[i],values[i]);}
        float before[12]={},basis[3][4]={},mat[12][4]={};
        bool normals=false,changed=false;
        if(mirror&&SUCCEEDED(d->GetPixelShaderConstantF(27,before,3))&&SUCCEEDED(d->GetVertexShaderConstantF(5,mat[0],12))){
            for(int i=0;i<3;i++)for(int j=0;j<3;j++)for(int k=0;k<3;k++)
                basis[i][j]+=(i==1?-1.f:1.f)*mat[i][k]*mat[9+k][j];
            const float gloss=m->controls[7];
            basis[0][3]=(terrain&&gloss<.35f)||gloss<0?0.f:variant>=2&&variant<=4?std::max(.76f,gloss):gloss;
            changed=SUCCEEDED(d->SetPixelShaderConstantF(27,basis[0],3));
            normals=changed&&SUCCEEDED(d->SetRenderState(D3DRS_COLORWRITEENABLE,7));
            variant=variant==5?7:6;
        }
        IDirect3DPixelShader9* original=useHD?enhanced[variant]:programs[variant];
        bool ok=(!mirror||normals)&&SUCCEEDED(d->SetTexture(13,m->orm?m->orm:m->tex))&&SUCCEEDED(d->SetTexture(14,grain))&&SUCCEEDED(d->SetTexture(15,m->tex))&&SUCCEEDED(d->SetPixelShaderConstantF(30,settings,2));
        HRESULT hr=E_FAIL;
        if(ok&&pom){
            if(SUCCEEDED(d->SetPixelShader(pom->shader[variant+(useHD?8:0)])))hr=fn();
            if(FAILED(hr)){
                pom->available=false;
                report("POM fallback variant=%d hr=%08x",variant,hr);
            }else if(!mirror&&(++pom->hits==1||pom->hits==10000||pom->hits==30000)){
                report("POM OK steps=%d draws=%u material=%08x",pom==&deep?8:4,pom->hits,m->hdId);
            }
        }
        if(ok&&FAILED(hr)&&SUCCEEDED(d->SetPixelShader(original)))hr=fn();
        color.restore();
        if(mirror){
            d->SetRenderState(D3DRS_COLORWRITEENABLE,0);
            if(changed)d->SetPixelShaderConstantF(27,before,3);
        }
        d->SetPixelShader(ps);d->SetTexture(15,old);d->SetPixelShaderConstantF(30,prev,2);
        d->SetTexture(13,oldOrm);drop(oldOrm);
        for(int i=0;i<6;i++)d->SetSamplerState(13,states[i],saved[12+i]);
        d->SetTexture(14,detail);drop(detail);
        for(int i=0;i<6;i++)d->SetSamplerState(14,states[i],saved[6+i]);
        for(int i=0;i<6;i++)d->SetSamplerState(15,states[i],saved[i]);
        drop(old);drop(ps);
        if(FAILED(hr)&&useHD){hdOff=true;report("HD disabled, retrying native RGB %08x",hr);return fn();}
        if(SUCCEEDED(hr)&&useHD&&(++hdHits==1||hdHits==10000||hdHits==30000))
            report("HD OK %u draws, %u textures, %u skipped",hdHits,hdCount,hdFailures);
        if(FAILED(hr)){failed=true;ready=false;report("Relief fallback %08x",hr);return fn();}
        if(++hits==1||hits==10000)report("Relief OK, %u draws",hits);
        if(settings[7]>0&&!mirror&&(++pbrHits==1||pbrHits==10000))
            report("PBR GGX OK %u, variant %d, strength %.2f",pbrHits,variant,settings[7]);
        return hr;
    }
};

