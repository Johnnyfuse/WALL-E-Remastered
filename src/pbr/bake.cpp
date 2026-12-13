// First half: existing height+normal. Second half: RGBA = occlusion,
// perceptual roughness, metallic fraction, emissive mask. 8 bytes/texel.
#define generate oldRelief
#include "../global/bake.cpp"
#undef generate
#include "classes.inc"
struct RGB {float r,g,b;};
static RGB unpack565(int a){
    return {float(a>>11)/31.f,float((a>>5)&63)/63.f,float(a&31)/31.f};
}
static RGB mix(RGB a,RGB b,float v){
    return {a.r+(b.r-a.r)*v,a.g+(b.g-a.g)*v,a.b+(b.b-a.b)*v};
}
extern "C" __declspec(dllexport) int generate(const unsigned char* src,int dim,int fmt,unsigned id,unsigned* out,float* ctrl){
    int code=oldRelief(src,dim,fmt,id,out,ctrl);
    if(code<0)return -1;
    const int count=dim*dim;
    unsigned* orm=out+count;
    const int kind=code%10;
    const auto tag=classify(id);
    const bool sand=kind==Sand||kind==Rubble,track=kind==Track;
    const bool neutral=(tag&1)!=0||fmt==16||fmt==32;
    const bool eve=(tag&2)!=0, robot=(tag&4)!=0, floor=(tag&8)!=0;
    const bool panel=kind==Panel,paint=kind==Paint;
    // Derive material variation independently of the baked light gradient.
    const float baseR=sand?.89f:track?.80f:eve?.205f:floor?.215f:paint?.49f:kind==Steel?.445f:panel?.365f:.58f;
    const float baseM=(sand||track||eve)?0.f:floor?.23f:paint?.09f:kind==Steel?(code==11?.78f:.48f):.115f;
    auto height=[&](int x,int y){
        if(sand){x&=dim-1;y&=dim-1;}else{x=std::clamp(x,0,dim-1);y=std::clamp(y,0,dim-1);}
        return (out[y*dim+x]>>24)*(1.f/255.f);
    };
    if(neutral){std::fill(orm,orm+count,0x00ffcc00u);return code;}
    for(int y=0;y<dim;y+=4)for(int x=0;x<dim;x+=4){
        const int len=fmt==1?8:16;
        const unsigned char* block=src+((y/4)*(dim/4)+x/4)*len+len-8;
        int a=block[0]+256*block[1],b=block[2]+256*block[3];
        RGB a0=unpack565(a),a1=unpack565(b);
        bool four=a>b||fmt==5;
        RGB pal[4]={a0,a1,mix(a0,a1,four?1.f/3.f:.5f),mix(a0,a1,2.f/3.f)};
        for(int j=0;j<4;j++)for(int i=0;i<4;i++){
            const int X=x+i,Y=y+j,k=Y*dim+X,idx=(block[4+j]>>(2*i))&3;
            if(!four&&idx==3){orm[k]=0x00ffcc00u;continue;}
            auto c=pal[idx];
            float mx=std::max(c.r,std::max(c.g,c.b)),mn=std::min(c.r,std::min(c.g,c.b));
            float chroma=mx-mn;
            float l=.25f*c.r+.60f*c.g+.15f*c.b;
            float h=height(X,Y),z=float(out[k]&255)/255.f;
            float basin=0,variation=0;
            // Two radii, clamped edges (or wrap for loose ground).
            for(int r:{1,dim>=128?4:2}){
                float axial=(height(X-r,Y)+height(X+r,Y)+height(X,Y-r)+height(X,Y+r))*.25f;
                float d=axial-h;
                basin+=std::max(0.f,d-.005f)*(r==1?1.25f:.83f);
                variation+=std::abs(d);
            }
            float wear=sat((1-z)*5+variation*2.5f);
            float joint=sat((.485f-h)*4.f);
            float occlusion=std::max(.42f,1.f-basin*1.47f-.23f*joint);
            float oxide=sat((c.r-c.b-.07f)*4)*sat((.65f-l)*3.6f)*sat((c.r-c.g)*8.f);
            float edge=sat((h-.52f)*6+wear*.5f)*sat((l-.18f)*3.f);
            float bare=(1-sat(chroma*3.2f))*sat((l-.09f)*4.f);
            float metal=baseM;
            if(!sand&&!track&&!eve){
                metal+=bare*edge*(robot?.64f:.36f);
                metal*=1-.82f*oxide;
                metal*=1-.72f*sat((chroma-.12f)*2.4f);
                metal*=1-.5f*joint;
                if(panel&&mn>.82f)metal*=.36f;
            }
            float rough=baseR+.22f*wear+.17f*joint+.26f*oxide+.08f*(.45f-l)-.16f*edge*bare;
            if(eve)rough=.21f+.16f*wear+.11f*joint;
            if(sand||track)rough=baseR+.095f*wear+.09f*joint;
            // Only isolated bright, saturated accents and high-contrast white
            // strips may emit. Broad areas of white paint should stay passive.
            float emit=0;
            if(!sand&&!track&&dim>=16){
                float signal=sat((mx-.78f)*5)*sat((chroma-.26f)*3.f);
                float strip=sat((mn-.89f)*10.f)*sat((h-.55f)*6);
                emit=std::max(signal*sat((h-.44f)*6.f),strip*.7f);
                if(paint||eve)emit*=c.b>c.r?.9f:.08f;
                if(eve&&c.b>c.r+.18f)emit=std::max(emit,sat((c.b-.4f)*2)*.86f);
            }
            orm[k]=(byteVal(emit)<<24)|(byteVal(occlusion)<<16)|
                (byteVal(std::clamp(rough,.18f,.985f))<<8)|byteVal(metal);
        }
    }
    return code;
}

#include "color.hpp"
