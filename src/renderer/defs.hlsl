#ifdef HD_RGB
sampler2D enhancedColor : register(s12);
#endif
sampler2D ormMap : register(s13);
sampler2D reliefMap : register(s15);
// x = maximum UV displacement, y = relief contrast, z = 1 / texture width, w = reflectance
float4 reliefCtrl : register(c30);
float3 safeUnit(float3 x){return x*rsqrt(max(dot(x,x),1e-12));}

sampler2D grainMap : register(s14);
float4 grainCtrl : register(c31);
