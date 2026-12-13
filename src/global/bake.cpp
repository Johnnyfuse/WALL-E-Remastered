#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdint>
#include "presets.hpp"
static float sat(float a){return std::clamp(a,0.f,1.f);}
static unsigned byteVal(float v){return (unsigned)(sat(v)*255.f+.5f);}
static float light565(unsigned p){
    return .25f*((p>>11)&31)/31.f+.6f*((p>>5)&63)/63.f+.15f*(p&31)/31.f;
}
extern "C" __declspec(dllexport) int generate(const unsigned char* src,int dim,int fmt,unsigned id,unsigned* out,float* ctrl){
    if(dim<4||dim>1024||(dim&(dim-1)))return -1;
    const int pixels=dim*dim;
    std::vector<float> value(pixels),height(pixels),narrowBand(pixels),large(pixels),tmp(pixels);
    if(fmt==1||fmt==5){
        int len=fmt==1?8:16;
        for(int y=0;y<dim;y+=4)for(int x=0;x<dim;x+=4){
            const unsigned char* block=src+((y/4)*(dim/4)+x/4)*len+(len-8);
            int a=block[0]+256*block[1],b=block[2]+256*block[3];
            float c0=light565(a),c1=light565(b);
            bool four=a>b||fmt==5;
            float shades[4]={c0,c1,four?(2*c0+c1)/3:(c0+c1)*.5f,four?(c0+2*c1)/3:(c0+c1)*.5f};
            for(int row=0;row<4;row++)for(int col=0;col<4;col++)
                value[(y+row)*dim+x+col]=shades[(block[4+row]>>(2*col))&3];
        }
    }else if(fmt==16)std::fill(value.begin(),value.end(),1.f);
    else if(fmt==32){
        for(int i=0;i<pixels;i++)value[i]=(.25f*src[i*4+2]+.6f*src[i*4+1]+.15f*src[i*4])/255.f;
    }else return -1;
    // High-frequency contrast estimates the amount of visible wear.
    double total=0,detail=0,contrast=0;
    for(int i=0;i<pixels;i++){float v=value[i];total+=v;contrast+=v*v;if(i%dim)detail+=std::abs(v-value[i-1]);}
    total/=pixels;detail/=pixels;
    float sd=(float)std::sqrt(std::max(contrast/pixels-total*total,0.));
    Sample m={id,Steel,1.12f,.79f,.055f};
    if(detail<.016f)m={id,Panel,.86f,.74f,.062f};
    if(detail>.075f)m={id,Rubble,1.15f,.69f,.032f};
    if(dim<=32)m={id,Panel,.31f,.48f,.019f};
    if(sd<.006f)m={id,Panel,0,0,0};
    int preset=0;
    for(const Sample& a:samples)if(a.id==id){m=a;preset=1;break;}
        const bool tile=m.kind==Sand||m.kind==Rubble;
        auto index=[&](int x,int y){if(tile)return (y&(dim-1))*dim+(x&(dim-1));
            return std::clamp(y,0,dim-1)*dim+std::clamp(x,0,dim-1);};
        auto blur=[&](const std::vector<float>& input,std::vector<float>& out,int r){
            for(int y=0;y<dim;y++)for(int x=0;x<dim;x++){
                float t=0;for(int k=-r;k<=r;++k)t+=input[index(x+k,y)]*(r+1-abs(k));
                tmp[y*dim+x]=t/((r+1)*(r+1));
            }
            for(int y=0;y<dim;y++)for(int x=0;x<dim;x++){
                float t=0;for(int k=-r;k<=r;k++)t+=tmp[index(x,y+k)]*(r+1-abs(k));
                out[y*dim+x]=t/((r+1)*(r+1));
            }
        };
        blur(value,narrowBand,1);blur(value,large,dim>=256?7:4);
        for(int y=0;y<dim;y++)for(int x=0;x<dim;x++){
            int i=y*dim+x;
            float mid=narrowBand[i]-large[i],fine=value[i]-narrowBand[i];
            float h=.5f+mid*.84f+fine*.55f;
            if(m.kind==Track)h=.5f+mid*1.55f+fine*.65f;
            if(m.kind==Rubble)h=.5f+mid*.96f+fine*.44f;
            if(m.kind==Sand)h=.5f+mid*1.38f+fine*.7f;
            if(m.kind==Paint)h=.5f+mid*.85f+fine*.70f;
            if(m.kind==Panel){
                // Prefer recessed joints to bright paint and baked gradients.
                h=.5f+std::clamp(mid*1.6f+fine*.95f,-.38f,.16f);
                if(m.id==0x92369bb5||m.id==0x5859b8af||m.id==0xbe1b00ef){
                    float seam=dim==128?68.5f:140.f;
                    float u=(x-seam)/(dim==128?1.05f:1.35f);
                    h=std::min(h,.5f-.39f*std::exp(-u*u));
                }
            }
            height[i]=std::clamp(h,.09f,.91f);
        }
        blur(height,narrowBand,1);
        for(int i=0;i<dim*dim;i++)height[i]=height[i]*.52f+narrowBand[i]*.48f;
        const float gain=m.kind==Panel?1.85f:(tile?2.25f:1.85f);
        for(int y=0;y<dim;y++){
            unsigned* row=out+y*dim;
            for(int x=0;x<dim;x++){
                float dx=(height[index(x-1,y)]-height[index(x+1,y)])*gain;
                float dy=(height[index(x,y-1)]-height[index(x,y+1)])*gain;
                float z=1.f/std::sqrt(1+dx*dx+dy*dy);
                row[x]=(byteVal(height[y*dim+x])<<24)|(byteVal(.5f+.5f*z*dx)<<16)|(byteVal(.5f+.5f*z*dy)<<8)|byteVal(z);
            }
        }

    ctrl[0]=m.scale/dim;ctrl[1]=m.contrast*1.28f;
    ctrl[2]=1.f/dim;ctrl[3]=m.spec;
    ctrl[4]=preset?(m.kind==Panel?.025f:(tile?.30f:m.kind==Track?.14f:.21f)):
       (sd<.006f||dim<32?0.f:(m.kind==Panel?.035f:m.kind==Rubble?.20f:.135f));
    ctrl[5]=dim*(tile?3.f:1.65f)/256.f;
    ctrl[6]=m.kind==Steel||m.kind==Panel?2.5f:1.f;
    ctrl[7]=0;
    return m.kind+preset*10;
}
