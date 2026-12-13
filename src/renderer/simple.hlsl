#ifdef HD_RGB
sampler2D enhancedColor : register(s12);
#endif
sampler2D ormMap:register(s13);
float4 material:register(c31);
sampler2D albedo : register(s0);
sampler2D layer : register(s15);
float4 controls : register(c30);
// Legacy vertex-colour path. There is no view vector or surface normal.
// Limit the change to small cavities and texture curvature.
float4 ph_base(float2 uv:TEXCOORD0,float4 lighting:COLOR0):COLOR0{
    float4 base=tex2D(albedo,uv);
#ifdef HD_RGB
    base.rgb=tex2D(enhancedColor,uv).rgb;
#endif
    float4 m=tex2D(layer,uv);
    float2 a=ddx(uv),b=ddy(uv);
    float fade=saturate(controls.z*rsqrt(max(1e-10,max(dot(a,a),dot(b,b)))))*saturate(controls.y);
    float factor=1+fade*(.44*(m.w-.5)-.22*(1-m.z));
    float4 orm=tex2D(ormMap,uv);
    float3 original=2*lighting.rgb*base.rgb*factor;
    float3 lit=original*(.56+.44*orm.r)+orm.a*base.rgb*.26;
    return float4(lerp(original,lit,material.w),lighting.a*base.a);
}
