    float2 uv=i.TexCoord.diffuse;
    float3 N=safeUnit(i.rmN.xyz),V=safeUnit(i.rmV.xyz);
    float3 dpX=-ddx(i.rmV.xyz),dpY=-ddy(i.rmV.xyz);
    float2 duX=ddx(uv),duY=ddy(uv);
    float3 px=cross(dpY,N),py=cross(N,dpX);
    float3 T=px*duX.x+py*duY.x;
    float3 B=px*duX.y+py*duY.y;
    float orient=dot(dpX,px)<0?-1:1;
    T=safeUnit(T)*orient;B=safeUnit(B)*orient;
    float footprint=max(dot(duX,duX),dot(duY,duY));
    float density=reliefCtrl.z*rsqrt(max(footprint,1e-12));
    float facing=saturate(dot(N,V));
    float reliefFade=saturate(i.rmN.w)*saturate(facing*5)*saturate(density*2.0);
#ifdef POM_STEPS
    // March from the top of the height field towards the surface. The
    // original UV is the middle plane. Preserve UV derivatives for each
    // sample by keeping the ray positions independent of previous heights.
    float2 ray=float2(dot(T,V),dot(B,V))*(reliefCtrl.x*reliefFade/(facing+.25));
    float texel=reliefCtrl.z;
    ray*=min(2.0,texel*5.0*rsqrt(max(1e-12,dot(ray,ray))));
    float top=.5;
    float below=tex2D(reliefMap,uv+ray*top).a-1;
    float hitT=-.5;
    float active=1;
    [unroll]for(int step=1;step<=POM_STEPS;step++){
        float level=.5-step*(1./POM_STEPS);
        float height=tex2D(reliefMap,uv+level*ray).a-(level+.5);
        float crossing=height>=0?active:0;
        float fracToTop=saturate(height/max(height-below,.00001));
        hitT=lerp(hitT,level+fracToTop*(1./POM_STEPS),crossing);
        active-=crossing;
        below=height;
    }
    float2 detailUV=uv+ray*hitT;
#else
    // Two height samples bound the offset at grazing angles and on atlas seams.
    float2 shift=float2(dot(T,V),dot(B,V))*(reliefCtrl.x*reliefFade/(facing+.45));
    float h0=tex2D(reliefMap,uv).w-.5;
    float h1=tex2D(reliefMap,uv+shift*h0).w-.5;
    float2 detailUV=uv+shift*((h0+h1)*.5);
#endif
    float4 relief=tex2D(reliefMap,detailUV);
    float3 grain=tex2D(grainMap,detailUV*grainCtrl.y*float2(1,grainCtrl.z)).rgb*2-1;
    float2 slope=(relief.xy*2-1+grain.xy*grainCtrl.x)*reliefFade;
    float3 adjusted=safeUnit(N+(T*slope.x+B*slope.y)*reliefCtrl.y);
    #ifdef HD_RGB
    float4 oDiffuse=tex2D(enhancedColor,detailUV);
#else
    float4 oDiffuse=tex2D(sDiffuse,detailUV);
#endif
    oDiffuse.w=tex2D(sDiffuse,uv).w;

    float3 baseColor=oDiffuse.xyz;
