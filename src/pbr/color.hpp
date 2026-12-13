// Rebuild a colour master for each indexed map at install time. Integer
// arithmetic keeps the bank hash independent of CPU vector optimisations.
#include <vector>
namespace colour {
static int channel(unsigned v,int shift){return int((v>>shift)&255);}
static int luma(unsigned v){return (channel(v,16)*3+channel(v,8)*6+channel(v,0)+5)/10;}
static unsigned decode(unsigned v,int bits){
    int g=(1<<bits)-1;
    return (((v>>(bits+5))*255+15)/31<<16)|((((v>>5)&g)*255+g/2)/g<<8)|((v&31)*255+15)/31;
}
static unsigned blend(unsigned a,unsigned b,int t,int n){
    unsigned v=0;
    for(int s:{0,8,16})v|=((channel(a,s)*(n-t)+channel(b,s)*t+n/2)/n)<<s;
    return v;
}
static unsigned word(const unsigned char* p){return p[0]+256u*p[1];}
static void unpack(const unsigned char* p,int n,int fmt,unsigned* pixels){
    if(fmt==16||fmt==32){
        for(int i=0;i<n*n;i++,p+=fmt/8){
            unsigned v=word(p);
            pixels[i]=fmt==16?decode(v&32767,5)|(v&32768?0xff000000u:0u):v|(word(p+2)<<16);
        }
        return;
    }
    for(int y=0;y<n;y+=4)for(int x=0;x<n;x+=4,p+=fmt==1?8:16){
        auto c=p+(fmt==1?0:8);
        unsigned a=word(c),b=word(c+2),u=decode(a,6),v=decode(b,6);
        bool four=fmt==5||a>b;
        unsigned rgb[]={u,v,blend(u,v,1,four?3:2),four?blend(u,v,2,3):0u};
        unsigned alpha[8]={255,255,255,255,255,255,255,255};
        unsigned long long indices=0;
        if(fmt==5){
            alpha[0]=p[0];alpha[1]=p[1];
            int k=p[0]>p[1]?7:5;
            for(int i=1;i<k;i++)alpha[i+1]=((k-i)*p[0]+i*p[1]+k/2)/k;
            if(k==5)alpha[6]=0;
            for(int i=7;i>=2;i--)indices=(indices<<8)|p[i];
        }
        for(int j=0;j<16;j++,indices>>=3){
            int i=(c[4+j/4]>>(2*(j%4)))&3;
            unsigned opacity=(!four&&i==3)?0:alpha[indices&7];
            pixels[(y+j/4)*n+x+j%4]=rgb[i]|(opacity<<24);
        }
    }
}
}
extern "C" __declspec(dllexport) int rebuild(const unsigned char* src,int n,int fmt,unsigned id,unsigned* dst){
    using namespace colour;
    if(n<4||n>1024||(n&(n-1))||(fmt!=1&&fmt!=5&&fmt!=16&&fmt!=32))return -1;
    unpack(src,n,fmt,dst);
    if(classify(id)&1)return 0;
    std::vector<unsigned> base(dst,dst+n*n);
    // Reduce small 4x4 codec steps, never mix opposite sides of a cutout.
    // A second, wider neighbourhood restores local contrast on soft surfaces.
    for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++){
        const int i=y*n+x;
        unsigned a=base[i];
        if((a>>24)<240)continue;
        int l=luma(a),delta=0,edges=0,wide=0,peak=0;
        bool inner=x>1&&x<n-2&&y>1&&y<n-2;
        for(int d:{-1,1,-n,n}){
            unsigned b=base[i+d];
            int diff=luma(b)-l;
            peak=std::max(peak,std::abs(diff));
            if((b>>24)<240){peak=256;break;}
            delta+=diff;
            if(fmt<=5&&((d==-1&&x%4==0)||(d==1&&x%4==3)||(d==-n&&y%4==0)||(d==n&&y%4==3)))
                edges+=diff*std::max(0,22-std::abs(diff));
            if(inner&&(base[i+2*d]>>24)>=240)wide+=luma(base[i+2*d])-l;
        }
        if(peak>=120)continue;
        int response=std::clamp(120-peak,0,84);
        int detail=std::clamp((edges*3-delta*5-wide*2)*response/(84*64),-10,10);
        if(!detail)continue;
        unsigned out=a&0xff000000u;
        for(int s:{0,8,16})out|=unsigned(std::clamp(channel(a,s)+detail,0,255))<<s;
        dst[i]=out;
    }
    return 1;
}
