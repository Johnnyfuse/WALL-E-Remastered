// s0 is the projected visibility of the original shadow volumes over white.
// Only the indirect pass reads a resolved copy of the opaque colour buffer.
sampler2D source : register(s0);
sampler2D fine : register(s1);
float4 stepUV : register(c0);
float4 tuning : register(c49);
float4 lampScale : register(c50);
// Catmull-Rom weights in source texels. Odd scales include texel centres.
float4 hdMaterial : register(c1);
float4 cubicHD(float t){
    float t2=t*t,t3=t*t2;
    return float4(-t+2*t2-t3,2-5*t2+3*t3,t+4*t2-3*t3,t3-t2)*.5;
}
float hdY(float3 c){return dot(c,float3(.25,.625,.125));}
float4 rebuildHD(float2 uv:TEXCOORD0):COLOR0{
    float2 xy=uv*stepUV.y;
    float2 pos=(floor(xy)+.5)*stepUV.x;
    float2 t=abs(frac(xy)-.5);
    float2 dir=(2*step(.5,frac(xy))-1)*stepUV.x;
    float4 h=cubicHD(t.x),v=cubicHD(t.y);
    // Explicit rows for the legacy D3DX compiler.
    float4 t00=tex2D(source,pos+dir*float2(-1,-1));
    float4 up=tex2D(source,pos+dir*float2(0,-1));
    float4 t02=tex2D(source,pos+dir*float2(1,-1));
    float4 t03=tex2D(source,pos+dir*float2(2,-1));
    float4 left=tex2D(source,pos+dir*float2(-1,0));
    float4 a=tex2D(source,pos+dir*float2(0,0));
    float4 b=tex2D(source,pos+dir*float2(1,0));
    float4 t13=tex2D(source,pos+dir*float2(2,0));
    float4 t20=tex2D(source,pos+dir*float2(-1,1));
    float4 c=tex2D(source,pos+dir*float2(0,1));
    float4 e=tex2D(source,pos+dir*float2(1,1));
    float4 t23=tex2D(source,pos+dir*float2(2,1));
    float4 t30=tex2D(source,pos+dir*float2(-1,2));
    float4 t31=tex2D(source,pos+dir*float2(0,2));
    float4 t32=tex2D(source,pos+dir*float2(1,2));
    float4 t33=tex2D(source,pos+dir*float2(2,2));
    float3 row0=h.x*t00.rgb+h.y*up.rgb+h.z*t02.rgb+h.w*t03.rgb;
    float3 row1=h.x*left.rgb+h.y*a.rgb+h.z*b.rgb+h.w*t13.rgb;
    float3 row2=h.x*t20.rgb+h.y*c.rgb+h.z*e.rgb+h.w*t23.rgb;
    float3 row3=h.x*t30.rgb+h.y*t31.rgb+h.z*t32.rgb+h.w*t33.rgb;
    float3 rgb=v.x*row0+v.y*row1+v.z*row2+v.w*row3;
    float4 lin=lerp(lerp(a,b,t.x),lerp(c,e,t.x),t.y);
    float3 lo=min(min(a.rgb,b.rgb),min(c.rgb,e.rgb));
    float3 hi=max(max(a.rgb,b.rgb),max(c.rgb,e.rgb));
    // When one diagonal is smooth, follow it instead of blurring across it.
    float da=abs(hdY(a.rgb-e.rgb)), db=abs(hdY(b.rgb-c.rgb));
    float contrast=hdY(hi-lo);
    float direction=(db-da)/(da+db+.026);
    // Barycentric interpolation preserves ramps on both diagonals.
    float d=direction>0?min(t.x,t.y):0;
    float3 diag=(1-t.x-t.y+d)*a.rgb+(t.x-d)*b.rgb+(t.y-d)*c.rgb+d*e.rgb;
    rgb=lerp(rgb,diag,.74*abs(direction)*smoothstep(.035,.28,contrast));
    // Luma-only local contrast avoids amplifying chroma errors in BC blocks.
    float reliefY=hdY(a.rgb-.25*(left.rgb+b.rgb+up.rgb+c.rgb));
    float amount=saturate(1-2*max(t.x,t.y))*smoothstep(.015,.085,contrast)*(1-.64*smoothstep(.26,.7,contrast));
    rgb+=clamp(reliefY*.19,-.034,.034)*amount;
    float3 extent=min(.018,(hi-lo)*.092);
    rgb=clamp(rgb,lo-extent,hi+extent);
    // Keep native interpolation at cutouts. The actual alpha still comes from s0.
    float mask=saturate(1-4*(max(max(a.a,b.a),max(c.a,e.a))-min(min(a.a,b.a),min(c.a,e.a))));
    // Atlas RGBA = steel, enamel, grit, rubber. Keep paint lettering,
    // high-contrast edges, very dark and very bright surfaces clean.
    float4 micro=tex2D(fine,uv*stepUV.z)-128.0/255.0;
    float chroma=max(rgb.r,max(rgb.g,rgb.b))-min(rgb.r,min(rgb.g,rgb.b));
    micro.r=lerp(micro.r,micro.g,smoothstep(.07,.24,chroma));
    float l=hdY(rgb);
    float visibility=smoothstep(.025,.23,l)*(1-smoothstep(.78,.99,l));
    visibility*=1-smoothstep(.16,.48,contrast);
    rgb+=clamp(dot(micro,hdMaterial)*stepUV.w,-.085,.085)*visibility;
    return float4(lerp(lin.rgb,rgb,mask),lin.a);
}


float4 reduce(float2 uv:TEXCOORD0):COLOR0 {
    float2 q = stepUV.xy, r = float2(q.x,-q.y);
    return .25*(tex2D(source, uv+q)+tex2D(source, uv-q)+tex2D(source, uv+r)+tex2D(source, uv-r));
}
float4 blur(float2 uv:TEXCOORD0):COLOR0 {
    float2 d=stepUV.xy;
    // Bilinear pairs, normalized kernel. Keep a fully lit pixel exactly white.
    float4 val = tex2D(source,uv)*0.15958;
    val += (tex2D(source,uv-d*1.4403)+tex2D(source,uv+d*1.4403))*0.26353;
    val += (tex2D(source,uv-d*3.3635)+tex2D(source,uv+d*3.3635))*0.12200;
    val += (tex2D(source,uv-d*5.2932)+tex2D(source,uv+d*5.2932))*0.03048;
    val += (tex2D(source,uv-d*7.2320)+tex2D(source,uv+d*7.2320))*0.00419;
    return saturate(val);
}
float4 compose(float2 uv:TEXCOORD0):COLOR0 {
    float3 broad=1-tex2D(source,uv).rgb;
    float3 contact=1-tex2D(fine,uv).rgb;
    float3 occ=broad*0.91+contact*0.14;
    return float4(1-saturate(occ*stepUV.z*float3(1.0,0.985,0.94)),1);
}

float4 projection : register(c1);
float4 screen : register(c2);
float4 keyLight : register(c3);
float4 solidDepth():COLOR0{return 1;}
sampler2D mapDepth : register(s2);
sampler2D lastDepth : register(s3);
float4 uSun : register(c24);
float4 vSun : register(c25);
float4 wSun : register(c26);
float4 viewX : register(c27);
float4 viewY : register(c28);
float4 viewZaxis : register(c29);
float4 mapFlags : register(c30);
float4 focusLamp : register(c31);
float3 toWorld(float3 v){
    return float3(dot(viewX.xyz,v),dot(viewY.xyz,v),dot(viewZaxis.xyz,v));
}
// c30 = sun strength, inverse atlas height, face size in texels, PCSS.
// Guard every tap at the edge of its own tile. Sun depth is linear;
// perspective lamp depth must be inverted before averaging blockers.
float2 atlasStep(){return mapFlags.y*float2(.5,1);}
float2 cubeUV(float axis,float side,float2 xy,float major,float slot,out float4 bounds){
    float2 base=float2(.5,0)+float2(axis,2*slot+(side<0?1:0))*mapFlags.z*atlasStep();
    bounds=float4(base+.5*atlasStep(),base+(mapFlags.z-.5)*atlasStep());
    float2 face=.5+xy*float2(.5,-.5)/max(.01,major);
    return clamp(base+(face*mapFlags.z+.5)*atlasStep(),bounds.xy,bounds.zw);
}
float filterMap(float2 st,float testZ,float legacy,float4 bounds,float factor,float receiver){
    float blocked=0;
    [branch]if(mapFlags.w<.5){
        [loop]for(int i=-1;i<=1;i++)[loop]for(int j=-1;j<=1;j++){
            float2 uv=clamp(st+float2(i,j)*atlasStep()*legacy,bounds.xy,bounds.zw);
            blocked+=tex2Dlod(mapDepth,float4(uv,0,0)).r<testZ?1:0;
        }
        blocked*=1./9;
    }else{
        float sum=0,count=0;
        float2 probe=atlasStep()*(factor>0?2.5:1.6/(1024*mapFlags.y));
        [loop]for(int k=0;k<5;k++){
            float2 offset=k==0?float2(0,0):float2(k==1||k==2?1:-1,k==1||k==3?1:-1);
            float2 p=clamp(st+probe*offset,bounds.xy,bounds.zw);
            float z=tex2Dlod(mapDepth,float4(p,0,0)).r;
            float hit=z<testZ?1:0;
            sum+=hit*(factor>0?.23*factor/max(.0001,factor-z):z);
            count+=hit;
        }
        float avg=sum/max(1,count);
        float radius=factor>0 ? .045*mapFlags.z*(receiver-avg)/max(.23,avg)/max(.23,receiver)
                              : (testZ-avg)*88*.037/(40*mapFlags.y);
        radius=count>0?clamp(.85+radius,.85,5.5):.85;
        // Fixed disk in shadow space so stationary objects stay stable.
        float2 unit=float2(1,0);
        [loop]for(int tap=0;tap<13;tap++){
            float2 dir=unit*sqrt((tap+.01)/12.);
            unit=float2(-.737369*unit.x-.67549*unit.y,.67549*unit.x-.737369*unit.y);
            float2 p=clamp(st+dir*radius*atlasStep(),bounds.xy,bounds.zw);
            blocked+=tex2Dlod(mapDepth,float4(p,0,0)).r<testZ?1:0;
        }
        blocked*=1./13;
    }
    return blocked;
}
float sunVisibility(float3 p,float3 n){
    float incidence=saturate(-dot(n,wSun.xyz));
    float4 v=float4(p+n*.047,1);
    float3 q=float3(dot(uSun,v),dot(vSun,v),dot(wSun,v));
    float edge=saturate((19.8-max(abs(q.x),abs(q.y)))*.21);
    float2 uv=(float2(.5,.5)+q.xy*float2(.025,-.025))*float2(.5,1)+.5*atlasStep();
    float depth=.5+(q.z-.032-.10*(1-incidence))/88;
    float4 bounds=float4(.5*atlasStep(),float2(.5,1)-.5*atlasStep());
    uv=clamp(uv,bounds.xy,bounds.zw);
    float occlusion=filterMap(uv,depth,1.12,bounds,0,0);
    float dz=(depth-tex2Dlod(mapDepth,float4(uv,0,0)).r)*88;
    // Fade large spans in enclosed rooms where the engine already baked the roof.
    return occlusion*edge*saturate(incidence*4)*saturate((36-p.z)/8)*(.25+.75*saturate((14-dz)*.1));
}
float bulbVisibility(float3 p,float3 n,float4 src,float slot,float historyWeight){
    float3 diff=p-src.xyz;
    float3 r=toWorld(diff+n*.035);
    float3 a=abs(r);
    float major=max(a.x,max(a.y,a.z));
    float2 xy;
    float axis,side;
    if(a.x>=a.y&&a.x>=a.z){xy=r.zy;axis=0;side=r.x;}
    else if(a.y>=a.z){xy=r.xz;axis=1;side=r.y;}
    else{xy=r.xy;axis=2;side=r.z;}
    float4 bounds;
    float2 uv=cubeUV(axis,side,xy,major,slot,bounds);
    float factor=src.w/(src.w-.23);
    float grazing=1-saturate(dot(n,-normalize(diff)));
    float bias=.024+major*(.006+.018*grazing);
    float z=factor*(1-.23/max(.23,major-bias));
    float shadow=filterMap(uv,z,1,bounds,factor,major);
    [branch]if(historyWeight>0){
        float old=tex2Dlod(lastDepth,float4(uv,0,0)).r;
        float len=.23*factor/max(.0001,factor-old);
        float3 blocker=src.xyz+(diff+n*.035)*len/max(major,.01);
        float2 ndc=abs(blocker.xy)*2/(projection.xy*max(.1,blocker.z));
        float outside=saturate((max(ndc.x,ndc.y)-.96)*12);
        if(old<z)shadow=max(shadow,outside*historyWeight*.86);
    }
    return shadow*saturate((major-.26)*4);
}

float viewZ(float2 uv){
    return projection.w/max(projection.z-tex2Dlod(source,float4(uv,0,0)).r,0.00001);
}
// Reconstruct view positions on the original pixel grid. Use the less
// discontinuous derivative on each axis to avoid tilting normals at silhouettes.
float3 offset3(float2 pos, float2 du, float z){
    float q=viewZ(pos+du);
    return float3(((pos-.5)*(q-z)+du*q)*projection.xy,q-z);
}
float3 closer(float3 a,float3 b){return abs(a.z)<abs(b.z)?a:-b;}
// Integrate the missing cosine-weighted arc from the local tangent to
// each horizon in a view-aligned slice (Jimenez et al., ATVI-TR-16-01).
// Subtracting the visible arc from its open-plane value keeps flat or
// tilted surfaces neutral even with very few angular samples.
float arcLoss(float horizon,float tangentH,float projectedCos,float projectedSin){
    float s=sqrt(saturate(1-horizon*horizon));
    float arc=acos(clamp(tangentH,-1,1))-acos(clamp(horizon,-1,1));
    return max(0,.5*(projectedCos*horizon*horizon+projectedSin*(horizon*s+arc)));
}
float4 gtao(float2 uv:TEXCOORD0):COLOR0{
    float2 pos=uv-.5*stepUV.xy;
    float z=viewZ(pos);
    float3 dx=closer(offset3(pos,float2(stepUV.x,0),z),offset3(pos,float2(-stepUV.x,0),z));
    float3 dy=closer(offset3(pos,float2(0,stepUV.y),z),offset3(pos,float2(0,-stepUV.y),z));
    float3 n=cross(dy,dx);
    n*=rsqrt(max(dot(n,n),1e-18));
    float3 eye=-normalize(float3((pos-.5)*projection.xy,1));
    float nv=saturate(dot(n,eye));
    float radius=1.10;
    float reach=min(.24*screen.y,screen.z*radius/max(.1,z));
    float noise=frac(52.982*frac(dot(floor(uv*screen.xy),float2(.06711056,.00583715))));
    float occlusion=0;
    // Stable spatial rotation; no history buffer or camera jitter required.
    [loop] for(int i=0;i<int(lampScale.z)*(z<48 && nv>.015);i++){
        float a=3.14159265*(noise+i)/lampScale.z;
        float2 dir=float2(cos(a),sin(a));
        float3 axis=float3(dir,0);
        float3 tangent=normalize(axis-eye*dot(axis,eye));
        float nt=dot(n,tangent);
        float inv=rsqrt(max(.00001,nv*nv+nt*nt));
        float jitter=frac(noise*4.17+i*.618034);
        [loop] for(int side=0;side<2;side++){
            float signDir=1-2*side;
            float ns=nt*signDir;
            float baseline=clamp(-ns*inv,-1,1);
            float horizon=baseline;
            [loop] for(int ring=0;ring<int(lampScale.w);ring++){
                float t=(ring+.38+.60*jitter)/lampScale.w;
                float2 du=floor(signDir*dir*(1.35+reach*t*t)+.5)*stepUV.xy;
                float3 d=offset3(pos,du,z);
                float d2=dot(d,d);
                float cs=dot(eye,d)*rsqrt(max(1e-10,d2));
                float2 edge=.5-abs(pos+du-.5);
                float inside=saturate(min(edge.x,edge.y)*100);
                float falloff=inside*saturate(1.18-d2*(1.18/(radius*radius)));
                // A small angular bias rejects quantization on a flat plane.
                horizon=max(horizon,baseline+falloff*(cs-baseline-.026));
            }
            occlusion+=arcLoss(horizon,baseline,nv,ns);
        }
    }
    float occ=min(.55,occlusion*(1.06/lampScale.z))*saturate((48-z)/25);
    return float4(occ,z,n.xy);
}

float4 ao(float2 uv:TEXCOORD0):COLOR0{
    float2 pos=uv-.5*stepUV.xy;
    float z=viewZ(pos);

    float3 dx=closer(offset3(pos,float2(stepUV.x,0),z),offset3(pos,float2(-stepUV.x,0),z));
    float3 dy=closer(offset3(pos,float2(0,stepUV.y),z),offset3(pos,float2(0,-stepUV.y),z));
    float3 normal=normalize(cross(dy,dx));
    float angle=6.2831853*frac(52.982*frac(dot(floor(uv*screen.xy),float2(.06711056,.00583715))));
    float2 dir=float2(cos(angle),sin(angle));
    float radius=.74;
    float size=min(screen.y*.23,screen.z*radius/z);
    float occ=0;
    [loop] for(int i=0;i<int(20*tuning.y);i++){
        float r=(i+.6)/20;
        float2 du=floor(dir*(2+size*r*r)+.5)*stepUV.xy;
        float3 diff=offset3(pos,du,z);
        float dist2=dot(diff,diff);
        float cosine=dot(diff,normal)*rsqrt(max(dist2,1e-8));
        float falloff=saturate(1-dist2/(radius*radius));
        occ+=max(0,cosine-.082)*falloff;
        dir=float2(-.7373688*dir.x-.6754903*dir.y,.6754903*dir.x-.7373688*dir.y);
    }
    float ambient=tuning.y*min(.48,occ*(3.15/20))*saturate((48-z)/25);
    // GTAO already ran in the spare half-resolution target. In this
    // case tuning.y is zero, so we never stack two occlusion estimates.
    [branch]if(lampScale.z>0)ambient=tex2Dlod(fine,float4(uv,0,0)).r;
    float shade=0;
    // Short steps towards the light in view space. Reject far-side silhouettes
    // and fade to unshadowed at the screen edges and in the distance.
    float facing=saturate(dot(normal,keyLight.xyz)*3.5);
    [branch] if(keyLight.w>0 && z<28 && facing>.04){
        float3 origin=float3((pos-.5)*projection.xy*z,z);
        float jitter=frac(angle*.159155);
        [loop] for(int k=0;k<14;k++){
            float t=(k+.6+jitter*.75)/14;
            float3 q=origin+keyLight.xyz*(.025+1.25*t*t);
            float2 st=.5+q.xy/(projection.xy*max(.15,q.z));
            float dz=q.z-viewZ(st);
            float bias=.009+.0016*z+.018*t;
            float margin=min(.5-abs(st.x-.5),.5-abs(st.y-.5));
            float hit=saturate((dz-bias)*38)*saturate((.23+.16*t-dz)*15);
            shade=max(shade,hit*saturate(margin*42)*(1-t*t));
        }
    }
    float shadow=shade*keyLight.w*facing*saturate((28-z)*.075);
    [branch]if(mapFlags.x>.5 && z<36){
        float occlusion=sunVisibility(float3((pos-.5)*projection.xy*z,z),normal);
        shadow=max(shadow,occlusion*mapFlags.x*(.115+.46*keyLight.w));
    }
    return float4(ambient+(1-ambient)*saturate(shadow*tuning.x),z,normal.xy);
}
float4 denoise(float2 uv:TEXCOORD0):COLOR0{
    float4 center=tex2Dlod(fine,float4(uv,0,0));
    float sum=0,weight=0;
    [loop]for(int i=-2;i<=2;++i){
        [loop]for(int j=-2;j<=2;++j){
            float4 value=tex2Dlod(fine,float4(uv+float2(i,j)*stepUV.zw,0,0));
            float k=saturate(1-abs(center.y-value.y)*52/max(.8,center.y));
            float2 slope=value.zw-center.zw;
            float orientation=lampScale.z>0?saturate(1.15-dot(slope,slope)*1.6):1;
            k*=k*exp(-.28*(i*i+j*j))*orientation;
            sum+=value.x*k; weight+=k;
        }
    }
    return float4(sum/max(weight,.001),center.y,0,1);
}
float4 applyAO(float2 uv:TEXCOORD0):COLOR0{
    float z=viewZ(uv);
    float sum=0,weight=0;
    [unroll]for(int i=-1;i<=1;i++){
        [unroll]for(int j=-1;j<=1;j++){
            float2 q=tex2D(fine,uv+float2(i,j)*stepUV.zw).rg;
            float k=saturate(1-abs(z-q.y)*64/max(.8,z));
            k*=k*exp(-.6*(i*i+j*j));
            sum+=q.x*k; weight+=k;
        }
    }
    float occlusion=sum/max(.15,weight);
    return float4(1-occlusion*float3(1,.97,.93),1);
}

float4 lamps[20] : register(c4);
float3 decodeOct(float2 rg){
    float2 p=rg*2-1;
    float3 n=float3(p,1-abs(p.x)-abs(p.y));
    n.xy+=float2(n.x>=0?-1:1,n.y>=0?-1:1)*saturate(-n.z);
    return (rg.x+rg.y)>0?n*rsqrt(max(dot(n,n),1e-10)):0;
}
float4 illuminate(float2 uv:TEXCOORD0):COLOR0{
    float2 pos=uv-.5*stepUV.xy;
    float z=viewZ(pos);

    float3 p=float3((pos-.5)*projection.xy*z,z);
    float3 dx=closer(offset3(pos,float2(stepUV.x,0),z),offset3(pos,float2(-stepUV.x,0),z));
    float3 dy=closer(offset3(pos,float2(0,stepUV.y),z),offset3(pos,float2(0,-stepUV.y),z));
    float3 n=normalize(cross(dy,dx));
    // Blue is the material gloss used by the SSR pass. Vary the lamp
    // lobe with the same roughness/metal response, including when SSR is off.
    float3 detail=tex2Dlod(fine,float4(pos,0,0)).rgb;
    float3 shadeNormal=decodeOct(detail.rg);
    float gloss=detail.b*detail.b;
    float lampPower=lerp(18,9+87*gloss,lampScale.y);
    float lampGain=lerp(.28,.095+.52*gloss,lampScale.y);
    float valid=saturate((dot(n,shadeNormal)-.55)*4)*saturate(3-2*dot(shadeNormal,shadeNormal));
    float3 matNormal=normalize(lerp(n,shadeNormal,.78*valid));
    float3 energy=0;
    float jitter=frac(52.982*frac(dot(floor(uv*screen.xy),float2(.06711056,.00583715))));
    [loop] for(int i=0;i<int(screen.w)*(z<61);++i){
        float4 src=lamps[2*i],color=lamps[2*i+1];
        float3 diff=src.xyz-p;
        float d2=dot(diff,diff);
        float rel=d2/(src.w*src.w);
        [branch] if(rel<1 && d2>.001){
            float len=sqrt(d2);
            float3 l=diff/len;
            float lambert=saturate(dot(l,matNormal))*saturate(dot(l,n)*5+.3);
            float attenuation=(1-rel)*(1-rel)/(1+3.4*rel);
            [branch] if(lambert*attenuation>.006){
                float cover=0;
                float3 origin=p+n*(.012+z*.0013);
                [loop] for(int j=0;j<16;++j){
                    float t=(j+.32+jitter*.65)/16;
                    float3 ray=lerp(origin,src.xyz,t*(.48+.49*t));
                    float2 st=.5+ray.xy/(projection.xy*max(.15,ray.z));
                    float margin=.5-max(abs(st.x-.5),abs(st.y-.5));
                    float dz=ray.z-viewZ(st);
                    float bias=.012+.0017*z+.02*t;
                    float thickness=.22+.065*len+.09*t;
                    float hit=saturate((dz-bias)*36)*saturate((thickness-dz)*12);
                    cover=max(cover,hit*saturate(margin*36)*saturate((1-t)*7));
                }
                float slot=abs(focusLamp.z-float(i))<.25?1:0;
                [branch]if(slot>0||abs(focusLamp.x-float(i))<.25){
                    float bulb=bulbVisibility(p,n,src,slot,slot>0?focusLamp.w:focusLamp.y);
                    cover=max(cover,bulb);
                }
                float shine=pow(saturate(dot(matNormal,normalize(l-normalize(p)))),lampPower);
                energy+=color.xyz*(lambert+lampGain*shine)*attenuation*(1-saturate((screen.z>0?.92:0)*cover*tuning.x));
            }
        }
    }
    return float4(energy*lampScale.x,z);
}
float4 mergeLights(float2 uv:TEXCOORD0):COLOR0{
    float z=viewZ(uv);
    float3 sum=0;float weights=0;
    [unroll]for(int i=-1;i<=1;i++)[unroll]for(int j=-1;j<=1;j++){
        float4 q=tex2D(fine,uv+float2(i,j)*stepUV.zw);
        float w=saturate(1-abs(z-q.w)*53/max(.8,z));
        w*=w*exp(-.56*(i*i+j*j));
        sum+=q.xyz*w;weights+=w;
    }
    float3 light=sum/max(.16,weights);
    return float4(light/(1+light*1.35),1);
}


// One diffuse bounce. The geometry buffer stores unit view normals and positive
// view depth at half resolution. The opaque colour copy includes local lights.
sampler2D litScene : register(s4);
sampler2D geometry : register(s5);
float4 bounceCtrl : register(c32);
float3 viewFromScreen(float2 uv,float z){
    return float3((uv-.5)*projection.xy*z,z);
}
float3 normOrZero(float3 p){return p*rsqrt(max(dot(p,p),1e-15));}
float4 bounceGeometry(float2 uv:TEXCOORD0):COLOR0{
    float2 pos=uv-.5*stepUV.xy;
    float z=viewZ(pos);
    float3 dx=closer(offset3(pos,float2(stepUV.x,0),z),offset3(pos,float2(-stepUV.x,0),z));
    float3 dy=closer(offset3(pos,float2(0,stepUV.y),z),offset3(pos,float2(0,-stepUV.y),z));
    float3 n=normOrZero(cross(dy,dx));
    float3 detailN=decodeOct(tex2Dlod(fine,float4(pos,0,0)).rg);
    float good=saturate((dot(n,detailN)-.55)*4)*saturate(3-2*dot(detailN,detailN));
    n=normOrZero(lerp(n,detailN,.28*good));
    return float4(n,min(z,4096));
}
float obstruction(float2 start,float2 end,float z0,float z1,float t){
    float2 uv=lerp(start,end,t);
    float z=z0*z1/max(lerp(z1,z0,t),.0001);
    float dz=z-viewZ(uv);
    return saturate((dz-.036-.002*z)*13);
}
sampler2D surfaceInfo:register(s6);
float4 showSSR:register(c33);
float shine(float2 uv){return tex2Dlod(surfaceInfo,float4(uv,0,0)).b;}
// Diffuse SSGI. Integrate visible increments along 10 azimuths. Occluded
// samples never donate colour. Direct contains no prior GI or reflected image.
float4 giPhase : register(c51);
float4 bounceGather(float2 uv:TEXCOORD0):COLOR0{
    float4 g=tex2Dlod(geometry,float4(uv,0,0));
    float2 pos=uv-.5*stepUV.xy;
    float3 p=viewFromScreen(pos,g.w);
    float noise=frac(52.982*frac(dot(floor(uv*screen.xy),float2(.06711056,.00583715))));
    float angle=.62831853*frac(noise+giPhase.x);
    float2 dir=float2(cos(angle),sin(angle));
    float reach=min(screen.y*.52,screen.z*.5*bounceCtrl.x/max(g.w,.3));
    float3 energy=0;
    [loop] for(int axis=0;axis<10*(g.w<52);axis++){
        float horizon=0;
        float jitter=frac(noise*3.71+giPhase.y+axis*.618034);
        [loop] for(int ring=0;ring<5;ring++){
            float t=(ring+.32+.68*jitter)*.20;
            float2 q=uv+floor(dir*(1.8+reach*t*t*t)+.5)*stepUV.zw;
            float2 samplePos=q-.5*stepUV.xy;
            float4 other=tex2Dlod(geometry,float4(q,0,0));
            float3 diff=viewFromScreen(samplePos,other.w)-p;
            float d2=dot(diff,diff);
            float3 ray=diff*rsqrt(max(d2,.00001));
            float cosIn=saturate(dot(g.xyz,ray)-.023);
            float cosOut=saturate(-dot(other.xyz,ray)+.024);
            float edge=saturate((.5-max(abs(q.x-.5),abs(q.y-.5)))*42);
            float close=saturate(d2*620);
            float atten=saturate(1-d2/(bounceCtrl.x*bounceCtrl.x));
            float newArc=max(0,cosIn-horizon);
            // Long rays see a smaller solid angle. Keep contact colour
            // while reducing duplicate light from the same horizon.
            float weight=(newArc+.115*cosIn)*sqrt(cosOut)*edge*close*atten;
            horizon=max(horizon,cosIn*edge*close*atten);
            [branch] if(weight>.0005){
                float nearBlock=max(obstruction(pos,samplePos,g.w,other.w,.18),
                                    obstruction(pos,samplePos,g.w,other.w,.39));
                float farBlock=max(obstruction(pos,samplePos,g.w,other.w,.61),
                                   obstruction(pos,samplePos,g.w,other.w,.82));
                float vis=1-max(nearBlock,farBlock);
                float3 c=tex2Dlod(litScene,float4(samplePos,0,0)).rgb;
                float3 flux=c*c;
                float y=dot(flux,float3(.25,.65,.1));
                // Prefer diffuse donors. Suppress sharp specular hits, keep
                // coloured light pools and bright emissive signs.
                float gloss=shine(samplePos);
                float3 color=max(0,lerp(y.xxx,flux,1.42));
                float power=(1-.59*gloss*gloss)*(1.06+.38*smoothstep(.45,.95,y));
                energy+=color*(weight*vis*power);
            }
        }
        dir=float2(.80901699*dir.x-.58778525*dir.y,.58778525*dir.x+.80901699*dir.y);
    }
    return float4(energy*(bounceCtrl.y/10)*saturate((52-g.w)/18),g.w);
}


float4 bounceSmooth(float2 uv:TEXCOORD0):COLOR0{
    float4 g=tex2Dlod(geometry,float4(uv,0,0));
    float3 sum=0;float weight=0;
    [loop]for(int i=-2;i<=2;++i)[loop]for(int j=-2;j<=2;++j){
        float2 q=uv+float2(i,j)*stepUV.zw*bounceCtrl.w;
        float4 v=tex2Dlod(fine,float4(q,0,0));
        float3 n=tex2Dlod(geometry,float4(q,0,0)).xyz;
        float3 plane=viewFromScreen(q-.5*stepUV.xy,v.a)-viewFromScreen(uv-.5*stepUV.xy,g.a);
        float edge=saturate(1-abs(dot(plane,g.xyz))*105/max(.9,g.a));
        float k=edge*saturate(1-abs(v.a-g.a)*12/max(.9,g.a))*saturate(3*dot(g.xyz,n)-2);
        k=k*k*exp(-.21*(i*i+j*j));
        weight+=k;sum+=v.rgb*k;
    }
    return float4(sum/max(.04,weight),g.a);
}
float4 bounceResolve(float2 uv:TEXCOORD0):COLOR0{
    float z=viewZ(uv);
    float3 sum=0;float weight=0;
    // Reconstruct from actual half-resolution sample centres. A nearby
    // surface across a crease can match Z but miss the receiver plane.
    float3 receiver=viewFromScreen(uv,z);
    float2 grid=(uv+.5*stepUV.xy)*screen.xy-.5;
    float2 nearest=floor(grid+.5);
    [loop]for(int i=-1;i<=1;++i)[loop]for(int j=-1;j<=1;++j){
        float2 index=nearest+float2(i,j);
        float2 q=(index+.5)*stepUV.zw;
        float4 v=tex2Dlod(fine,float4(q,0,0));
        float3 n=tex2Dlod(geometry,float4(q,0,0)).xyz;
        float3 delta=viewFromScreen(q-.5*stepUV.xy,v.a)-receiver;
        float k=saturate(1-abs(v.a-z)*24/max(.9,z));
        k*=saturate(1-abs(dot(n,delta))/(.009+.003*z));
        k=k*k*exp(-.72*dot(index-grid,index-grid));
        weight+=k;sum+=v.rgb*k;
    }
    float3 irradiance=sum/max(.25,weight);
    float3 base=tex2D(litScene,uv).rgb;
    float y=dot(base,float3(.25,.65,.10));
    // Conserve dark markings and highlight headroom. Blend the increment
    // only, retaining the frame's original colour samples and alpha.
    // Use the gloss response from the PBR pass. Keep dark seams and
    // white paint legible without globally adjusting exposure.
    float material=1-.43*shine(uv);
    float3 diffuse=(.076+.65*base)*smoothstep(.014,.115,y)*material;
    diffuse*=1-.88*smoothstep(.37,.98,y);
    float lightY=dot(irradiance,float3(.25,.65,.10));
    irradiance=lerp(lightY.xxx,irradiance,.98)/(1+1.42*lightY);
    float3 add=max(0,sqrt(base*base+diffuse*irradiance)-base);
    add=min(1-base,add/(1+add*4.2));
    return float4(add*bounceCtrl.z,1);
}

// Scene-linear distances in camera space, projected onto the original depth grid.
float2 projectRay(float3 p){return .5+p.xy/(projection.xy*max(p.z,.01));}
float4 traceData(float2 uv, out float4 info){
    float2 pos=uv-.5*stepUV.xy;
    float gloss=shine(pos);
    float z=viewZ(pos);
    float4 hit=0;
    info=float4(0,gloss,0,0);
    [branch] if(gloss>.08 && z<52){
        float3 p=viewFromScreen(pos,z);
        float3 eye=normOrZero(p);
        // A wider derivative stabilises rays on long floors at grazing angles.
        float2 dx=stepUV.xy*float2(5,0),dy=stepUV.xy*float2(0,5);
        float3 n=normOrZero(cross(closer(offset3(pos,dy,z),offset3(pos,-dy,z)),
                                   closer(offset3(pos,dx,z),offset3(pos,-dx,z))));
        float3 bump=tex2Dlod(geometry,float4(uv,0,0)).xyz;
        n=normOrZero(lerp(n,bump,(.32-.28*gloss)*saturate((dot(bump,n)-.75)*5)));
        float3 ray=reflect(eye,n);
        float facing=saturate(-dot(n,eye));
        float bias=.024+.0019*z;
        p+=n*bias;
        float limit=min(32.,(z-.30)/max(-ray.z,.001));
        float lower=0,upper=0;
        float jitter=frac(52.982*frac(dot(floor(uv*screen.xy),float2(.06711056,.00583715))));
        [loop]for(int k=1;k<=40;++k){
            float u=(k-.45*jitter)*.025;
            float dist=.04+limit*u*u;
            float3 q=p+ray*dist;
            float2 at=projectRay(q);
            if(q.z<.25)break;
            // The final quadratic step can overshoot the viewport by many pixels.
            // Intersect the ray with the frustum instead of losing the last hit.
            bool exitScreen=any(abs(at-.5)>.499);
            if(exitScreen){
                float2 slope=projection.xy*.499;
                float2 signUV=float2(at.x>=.5?1:-1,at.y>=.5?1:-1);
                float2 clipD=(slope*p.z-signUV*p.xy)/max(signUV*ray.xy-slope*ray.z,.000001);
                dist=clamp(min(clipD.x,clipD.y),lower,dist);
                q=p+ray*dist;at=projectRay(q);
                info.z=1;
            }
            float delta=q.z-viewZ(at);
            if(delta>0){
                upper=dist;
                break;
            }
            if(exitScreen)break;
            lower=dist;
        }
        [branch] if(upper>.0){
            [unroll] for(int j=0;j<6;++j){
                float mid=.5*(lower+upper);
                float3 q=p+ray*mid;
                if(q.z>viewZ(projectRay(q)))upper=mid;else lower=mid;
            }
            float3 q=p+ray*upper;
            float2 at=projectRay(q);
            float delta=abs(q.z-viewZ(at));
            float2 edge=min(at,1-at);
            float border=smoothstep(.001,.061,min(edge.x,edge.y));
            float quality=border*saturate((52-z)/12);
            info=float4(upper,gloss,1-border,0);
            quality*=saturate(1.35-delta/(.17+.013*q.z))*saturate((upper-.045)*12);
            float3 other=tex2Dlod(geometry,float4(at,0,0)).xyz;
            quality*=saturate(.85-dot(ray,other)*3)*saturate(facing*14);
            quality*=saturate(1-upper/(7+27*gloss));
            float fresnel=pow(1-facing,4);
            float amount=quality*gloss*(.09+.19*gloss+.31*fresnel);
            float3 c=tex2Dlod(litScene,float4(at,0,0)).rgb;
            hit=float4(c,1)*amount;
            info.w=amount;
        }
    }
    return hit;
}
float4 ssrTrace(float2 uv:TEXCOORD0):COLOR0{
    float4 extra;return traceData(uv,extra);
}
struct RayOutput {float4 value:COLOR0;float4 meta:COLOR1;};
RayOutput ssrMotion(float2 uv:TEXCOORD0){
    RayOutput o;
    o.value=traceData(uv,o.meta);
    return o;
}
// Blur reflected radiance and its coverage together. Reject discontinuities in depth,
// material and orientation, including the rims of foreground objects.
float4 ssrFilter(float2 uv:TEXCOORD0):COLOR0{
    float gloss=shine(uv-.5*stepUV.xy);
    float4 g=tex2Dlod(geometry,float4(uv,0,0));
    float4 sum=tex2Dlod(fine,float4(uv,0,0));
    float weights=1;
    [branch] if(gloss>.08){
        [unroll] for(int i=0;i<12;++i){
            float a=i*2.39996;
            float2 q=uv+stepUV.zw*(.85+2.7*(1-gloss))*sqrt(.48*(i+1))*float2(cos(a),sin(a));
            float4 nb=tex2Dlod(geometry,float4(q,0,0));
            float wt=saturate(1-4*abs(shine(q-.5*stepUV.xy)-gloss))*saturate(1-abs(nb.w-g.w)*12/max(1,g.w))*saturate(5*dot(nb.xyz,g.xyz)-4);
            wt*=1-.05*i;
            weights+=wt;sum+=wt*tex2Dlod(fine,float4(q,0,0));
        }
    }
    return sum/weights;
}
float4 ssrCompose(float2 uv:TEXCOORD0):COLOR0{
    float gloss=shine(uv);
    float z=viewZ(uv);
    float4 sum=0;float weights=0;
    [unroll]for(int i=-1;i<=1;i++)[unroll]for(int j=-1;j<=1;j++){
        float2 at=uv+float2(i,j)*stepUV.zw;
        float zn=tex2Dlod(geometry,float4(at,0,0)).w;
        float wt=saturate(1-abs(zn-z)*35/max(1,z))*exp(-.52*(i*i+j*j));
        sum+=wt*tex2Dlod(fine,float4(at,0,0));weights+=wt;
    }
    sum*=tuning.z*saturate(gloss*8)/max(.4,weights);
    float3 base=tex2Dlod(litScene,float4(uv,0,0)).rgb;
    sum*=saturate(dot(base,float3(1.6,3.6,.8)));
    return showSSR.x>0?float4(sum.rgb*3,1):sum;
}

// Two unfiltered half-resolution buffers describe the receiving surface and
// the hit. The previous colour has premultiplied coverage, just like the trace.
sampler2D prevReflection:register(s7);
sampler2D prevSurface:register(s8);
sampler2D rayInfo:register(s9);
sampler2D prevRay:register(s10);
float4 oldX:register(c34);
float4 oldY:register(c35);
float4 oldZ:register(c36);
float4 oldLens:register(c37);
float3 previousPoint(float4 p){return float3(dot(oldX,p),dot(oldY,p),dot(oldZ,p));}
// s7 holds the *diffuse* history during this pass. SSR owns it later.
// Reconstruct the previous bilinear footprint manually to keep silhouettes clean.
float4 giAccumulate(float2 uv:TEXCOORD0):COLOR0{
    float4 now=tex2Dlod(fine,float4(uv,0,0));
    [branch] if(oldLens.z>.5 && now.w<=52){
    float4 geo=tex2Dlod(geometry,float4(uv,0,0));
    float3 n=previousPoint(float4(geo.xyz,0));
    float3 pointOld=previousPoint(float4(viewFromScreen(uv-.5*stepUV.xy,geo.w),1));
    float2 q=.5+pointOld.xy/(max(.1,pointOld.z)*oldLens.xy)+.5*stepUV.xy;
    float2 dist=(q-uv)*screen.xy;
    float trust=saturate(1.10-length(dist)*.018);
    [branch] if(all(abs(q-.5)<=.499)&&pointOld.z>.05&&trust>0){
    float2 grid=q*screen.xy-.5;
    float2 f=frac(grid);
    float3 total=0;float weights=0;
    [unroll]for(int k=0;k<4;k++){
        float2 offset=float2(k%2,k/2);
        float2 at=(floor(grid)+.5+offset)*stepUV.zw;
        float4 oldG=tex2Dlod(prevSurface,float4(at,0,0));
        float3 p=float3((at-.5-.5*stepUV.xy)*oldLens.xy,1)*oldG.w;
        float2 bilinear=1-abs(f-offset);
        float quality=saturate(1.35-abs(dot(n,p-pointOld))/(.015+.0045*geo.w));
        quality*=saturate(1.3-abs(oldG.w-pointOld.z)/(.04+.027*geo.w));
        quality*=saturate((dot(oldG.xyz,n)-.83)*8);
        float w=quality*bilinear.x*bilinear.y;
        total+=tex2Dlod(prevReflection,float4(at,0,0)).rgb*w;
        weights+=w;
    }
    float3 old=total/max(weights,.0001);
    float3 lo=now.rgb,hi=now.rgb;
    [unroll]for(int i=0;i<4;i++){
        float2 off=i==0?float2(-1,0):i==1?float2(1,0):i==2?float2(0,-1):float2(0,1);
        float4 v=tex2Dlod(fine,float4(uv+off*stepUV.zw,0,0));
        float3 nearby=lerp(now.rgb,v.rgb,saturate(1-abs(v.w-now.w)/(.025+.018*now.w)));
        lo=min(lo,nearby);hi=max(hi,nearby);
    }
    float3 margin=.005+.22*(hi-lo)+.075*hi;
    float reaction=saturate(1.16-length(old-now.rgb)/(.075+.62*length(hi)));
    float alpha=.855*trust*saturate(weights*1.4)*reaction;
    now.rgb=lerp(now.rgb,clamp(old,lo-margin,hi+margin),alpha); } } return now;
}


float4 ssrAccumulate(float2 uv:TEXCOORD0):COLOR0{
    float4 now=tex2Dlod(fine,float4(uv,0,0));
    float4 meta=tex2Dlod(rayInfo,float4(uv,0,0));
    float4 result=now;
    [branch] if(oldLens.z>0 && meta.y>.08 && (now.a>.001||meta.z>.01)){
        float4 g=tex2Dlod(geometry,float4(uv,0,0));
        float3 p=viewFromScreen(uv-.5*stepUV.xy,g.w);
        float3 n=previousPoint(float4(g.xyz,0));
        float3 s=previousPoint(float4(p,1));
        // Reflect the hit through the tangent plane: the virtual image lies
        // behind the receiver on the original eye ray. Reproject that image.
        float3 image=previousPoint(float4(p+normOrZero(p)*meta.x,1));
        float2 q=.5+image.xy/(max(.1,image.z)*oldLens.xy)+.5*stepUV.xy;
        float3 dir=float3((q-.5-.5*stepUV.xy)*oldLens.xy,1);
        float plane=dot(s,n)/min(-.02,dot(n,dir));
        float4 prevG=tex2Dlod(prevSurface,float4(q,0,0));
        float4 last=tex2Dlod(prevRay,float4(q,0,0));
        float4 history=tex2Dlod(prevReflection,float4(q,0,0));
        float2 gap=min(q,1-q);
        float conf=oldLens.z*saturate(min(gap.x,gap.y)*200)*saturate(image.z*3);
        conf*=saturate((dot(prevG.xyz,n)-.86)*9)*saturate(1-abs(last.y-meta.y)*14);
        conf*=saturate(1.45-abs(prevG.w-plane)/(.035+.012*g.w));
        float expected=max(0,image.z-plane)*length(dir);
        float match=saturate(1.4-abs(expected-last.x)/(.32+.13*meta.x));
        conf*=lerp(match,.64,meta.z);
        float2 motion=(q-uv)*screen.xy;
        conf*=saturate(1.2-length(motion)*.025);
        // Bound the history by the current local colour and visibility.
        float4 lo=now,hi=now;
        [unroll]for(int i=0;i<4;i++){
            float2 off=i==0?float2(-1,0):i==1?float2(1,0):i==2?float2(0,-1):float2(0,1);
            float4 tap=tex2Dlod(fine,float4(uv+off*stepUV.zw,0,0));
            lo=min(lo,tap);hi=max(hi,tap);
        }
        float4 delta=abs(history-now);
        float difference=max(max(delta.x,delta.y),max(delta.z,delta.a*.65));
        conf*=saturate(1.25-difference*6);
        float slack=.006+.010*meta.z;
        history=clamp(history,max(0,lo-slack),hi+slack);
        history.rgb=min(history.rgb,history.a);
        result=lerp(now,history,.79*conf);
    }
    return result;
}

// Integrate view-space radiance after the surface lighting and SSR.
// The scene depth terminates every ray; all units are game world units.
float4 beam[10] : register(c38);
float4 airCtrl : register(c48);
float blockedAtLight(float3 diff,float radius,float slot){
    float3 r=toWorld(diff);
    float3 a=abs(r);
    float major=max(a.x,max(a.y,a.z));
    float2 xy;float side,axis;
    if(a.x>=max(a.y,a.z)){xy=r.zy;axis=0;side=r.x;}
    else if(a.y>=a.z){xy=r.xz;axis=1;side=r.y;}
    else{xy=r.xy;axis=2;side=r.z;}
    float4 bounds;
    float2 uv=cubeUV(axis,side,xy,major,slot,bounds);
    float z=radius/(radius-.23)*(1-.23/max(.23,major-.06));
    float limit=tex2Dlod(mapDepth,float4(uv,0,0)).r;
    return saturate((z-limit)*180);
}
float4 airTrace(float2 uv:TEXCOORD0):COLOR0{
    float2 pos=uv-.5*stepUV.xy;
    float z=viewZ(pos);
    float3 eye=viewFromScreen(pos,1);
    float len=length(eye);
    float3 ray=eye/len;
    float end=min(56,z*len);
    float3 sum=0;
    float noise=frac(52.982*frac(dot(floor(uv*screen.xy),float2(.06711056,.00583715))));
    [branch] if(airCtrl.x>.001){
        float3 rate=float3(dot(uSun.xyz,ray),dot(vSun.xyz,ray),dot(wSun.xyz,ray));
        float3 start=float3(uSun.w,vSun.w,wSun.w);
        float dt=min(37,end)/32;
        float integral=0;
        [loop] for(int i=0;i<32;i++){
            float t=dt*(i+.08+.84*noise);
            float3 q=start+rate*t;
            float2 st=float2(.25,.5)+q.xy*float2(.0125,-.025)+.5*atlasStep();
            float blocker=tex2Dlod(mapDepth,float4(clamp(st,float2(.001,.001),float2(.499,.999)),0,0)).r;
            float lit=saturate((blocker-.5-q.z/88)*600+.65);
            float inside=saturate((19.85-max(abs(q.x),abs(q.y)))*.19);
            // Fade the local map into a low-contrast distant dust term.
            integral+=lerp(.48,lit,inside)*saturate((t-2.1)*.225)*exp2(-.032*t);
        }
        float forward=saturate(dot(ray,-wSun.xyz));
        float phase=.76+.92*forward*forward;
        sum+=float3(1,.705,.395)*(.00635*dt*integral*airCtrl.x*phase);
    }
    // Limit each light to its actual ray/sphere intersection before sampling.
    [loop]for(int k=0;k<int(airCtrl.y);k++){
        float4 src=lamps[2*k],c=lamps[2*k+1],axis=beam[k];
        // Move the apparent origin back to the emitter. The direct lighting
        // path offsets it from the wall to avoid self shadowing.
        float strip=(c.w==3||c.w==7)?1:0;
        float3 center=src.xyz-axis.xyz*(c.w==3?.38:c.w==7?.14:0);
        float r=strip>0?src.w*1.23:min(src.w,10.);
        float proj=dot(center,ray);
        float chord=r*r-dot(center,center)+proj*proj;
        float root=sqrt(max(0,chord));
        float nearT=max(.15,proj-root),farT=min(end,proj+root);
        [branch] if(farT>nearT && chord>0){
            float dt=(farT-nearT)/8;
            float scatter=0;
            [loop]for(int j=0;j<8;j++){
                float t=nearT+dt*(j+.15+.7*noise);
                float3 p=ray*t,diff=p-center;
                float d2=dot(diff,diff);
                float rel=saturate(d2/(r*r));
                float3 wedge=diff+axis.xyz*(strip*.53+(c.w==6?.7:0));
                float cosine=dot(axis.xyz,wedge)*rsqrt(.015+dot(wedge,wedge));
                float cone=axis.w>0?.09+1.75*smoothstep(axis.w,.96,cosine):.29;
                float attenuation=(1-rel)*(1-rel)/(1+4*rel);
                float3 check=p-.59*diff;
                float2 st=projectRay(check);
                float dz=check.z-viewZ(st);
                float margin=saturate((.5-max(abs(st.x-.5),abs(st.y-.5)))*32);
                float cover=saturate((dz-.06)*6)*margin;
                float slot=abs(focusLamp.z-k)<.25?1:0;
                [branch]if(airCtrl.w>.5&&(slot>0||abs(focusLamp.x-k)<.25))
                    cover=max(cover,blockedAtLight(p-src.xyz,src.w,slot)*saturate((src.w-sqrt(d2))*.85));
                scatter+=cone*attenuation*(1-.94*cover)*saturate(t*.4);
            }
            sum+=lampScale.x*c.rgb*(scatter*dt/r)*(c.w==6?.21:strip>0?.61:.30);
        }
    }
    sum*=tuning.w;
    return float4(sum/(1+sum*2.1),min(90,z));
}
float4 airResolve(float2 uv:TEXCOORD0):COLOR0{
    float z=min(90,viewZ(uv));
    float3 sum=0;
    float total=0;
    [unroll]for(int i=-1;i<=1;++i)[unroll]for(int j=-1;j<=1;++j){
        float2 off=float2(i,j);
        float4 s=tex2D(fine,uv+off*stepUV.zw);
        float f=saturate(1-abs(s.w-z)*21/max(1,z));
        float wt=f*f*exp2(-.74*dot(off,off));
        sum+=s.xyz*wt;total+=wt;
    }
    float3 color=sum/max(.15,total);
    float extinction=dot(color,float3(.26,.47,.19));
    return airCtrl.z>0?float4(color*airCtrl.z,1):float4(color,extinction);
}

