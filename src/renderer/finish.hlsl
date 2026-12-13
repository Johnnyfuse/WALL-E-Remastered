    // Preserve baked lighting. Add only the change from the displaced normal.
    float3 detailLight=safeUnit(i.rmL.xyz+V*.18);
    float local=saturate(dot(adjusted,detailLight)*.64+.36)-saturate(dot(N,detailLight)*.64+.36);
    float highlight=pow(saturate(dot(adjusted,rmH)),14)-pow(saturate(dot(N,rmH)),14);
    float cavity=min(relief.w-.5,0)*reliefFade;
    float energy=.6+.4*i.rmL.w;
    oDiffuse.rgb*=max(.54,1+local*1.32*energy+cavity*.67+grain.z*grainCtrl.x*reliefFade*.55);
    oDiffuse.rgb+=highlight*reliefCtrl.w*saturate(rmY*4)*energy;

    // GGX in linear light. Use the game's irradiance/lightmap as a diffuse
    // estimate; convert back to display space before the native fog and bloom.
    float4 orm=tex2D(ormMap,detailUV);
#ifdef POM_STEPS
    // Broaden the GGX lobe where a pixel spans many different normals.
    // Limit the variance so fine paint scratches keep their highlights.
    float3 nx=ddx(adjusted),ny=ddy(adjusted);
    float variance=min(.125,.125*(dot(nx,nx)+dot(ny,ny)));
    float rough=clamp(sqrt(orm.g*orm.g+variance)+.04*(1-reliefFade),.23,.98);
#else
    float rough=clamp(orm.g+.07*(1-reliefFade),.23,.98);
#endif
    float metal=orm.b;
    float nv=max(.055,saturate(dot(adjusted,V)));
    float3 key=safeUnit(i.rmL.xyz);
    float nl=saturate(dot(adjusted,key));
    float3 halfDir=safeUnit(key+V);
    float nh=saturate(dot(adjusted,halfDir));
    float vh=saturate(dot(V,halfDir));
    float a2=rough*rough;
    a2*=a2;
    float denom=nh*nh*(a2-1)+1;
    float D=a2/(3.14159265*denom*denom+.000001);
    float k=(rough+1)*(rough+1)*.125;
    float visibility=.25/((nv*(1-k)+k)*(nl*(1-k)+k));
    float3 f0=lerp(.04,baseColor*baseColor,metal);
    float3 fresnel=f0+(1-f0)*pow(1-vh,5);
    float3 diffuseShare=(1-fresnel)*(1-metal);
    float3 lit=max(0,rmRaw*rmGain*(1-.112*rmOver));
    float3 indirect=lit*lit;
    float3 diffuse=indirect*diffuseShare;
    float lightWeight=saturate(i.rmL.w)*saturate(5*rmY);
    float3 sunTint=float3(1,.93,.81);
    float3 specular=D*visibility*nl*lightWeight*fresnel*sunTint;
    // Bound highlight energy on the 8-bit target. Smooth surfaces keep a
    // tighter lobe, while the SSR pass supplies the real reflected scene.
    specular=specular/(1+specular*1.9);
    float3 grazing=f0+(max(1-rough,f0)-f0)*pow(1-nv,5);
    float3 ambientTint=lerp(float3(.26,.195,.145),float3(.57,.72,.94),rmSky);
#ifdef POM_STEPS
    float cavityAO=saturate(orm.r+cavity*.25);
    float specAO=saturate(cavityAO+(1-cavityAO)*nv*nv);
    float3 ambientSpec=grazing*ambientTint*(.054+.23*(1-rough))*saturate(4*rmY)*specAO;
#else
    float3 ambientSpec=grazing*ambientTint*(.054+.18*(1-rough))*saturate(4*rmY);
#endif
    float3 surface=(diffuse+indirect*metal*.57+ambientSpec)*orm.r;
    surface*=max(.45,1+local*2.0*energy+grain.z*grainCtrl.x*reliefFade*.68);
    // Limit grazing reflections under the game's second, post-light bloom pass.
    float directGain=lerp(.205,.83,rmActor)*lerp(.48,1,saturate(nv*2));
#ifdef POM_STEPS
    surface+=specular*directGain*lerp(.45,1,specAO);
#else
    surface+=specular*directGain*lerp(.52,1,orm.r);
#endif
    float3 result=sqrt(max(surface,.0000001));
    result+=rmActor*rmSky*rmF*saturate(4*rmY)*float3(.056,.075,.095);
    result+=orm.a*baseColor*.36;
    float blend=grainCtrl.w*rmGeometry;
    oDiffuse.rgb=max(0,lerp(oDiffuse.rgb,result,blend));

