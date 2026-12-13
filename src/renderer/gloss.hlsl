sampler2D ormMap:register(s13);
float4 material:register(c31);
sampler2D albedo:register(s0);
float4 basis:register(c27);
float4 ph_base(float2 uv:TEXCOORD0,float4 light:COLOR0):COLOR0{
    float4 orm=tex2D(ormMap,uv);
    float gloss=basis.w*lerp(1,saturate((1-orm.g)*1.32+.32*orm.b)*orm.r,saturate(material.w));
    return float4(0,0,gloss,light.a*tex2D(albedo,uv).a);
}
