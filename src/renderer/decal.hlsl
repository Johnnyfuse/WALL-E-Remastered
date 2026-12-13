// Zouna PC skinned meshes, in original bind coordinates.
float4 viewRows[4]:register(c5);
float4 projection[4]:register(c10);
float4 worldRows[4]:register(c14);
float4 layout:register(c48);
float4 bones[48]:register(c51);
sampler2D decal:register(s0);
float4 rows(float4 v,float4 m[4]){
    return float4(dot(v,m[0]),dot(v,m[1]),dot(v,m[2]),dot(v,m[3]));
}
void transfer(float4 p:POSITION0,float4 bone:BLENDINDICES0,out float4 clipPos:POSITION,out float3 coord:TEXCOORD0){
    int b=(int)bone.x;
    float4 skinned=float4(dot(p,bones[b]),dot(p,bones[b+1]),dot(p,bones[b+2]),1);
    float4 scene=rows(skinned,worldRows);
    clipPos=rows(rows(scene,viewRows),projection);
    clipPos.z-=0.000004*clipPos.w;
    coord=float3(.5+layout.x*p.x*layout.z,.5+(layout.y-p.y)*layout.z,p.z*layout.x-layout.w);
}
float4 gain:register(c0);
float4 paint(float3 coord:TEXCOORD0):COLOR0 {
    float4 c=tex2D(decal,coord.xy);
    clip(coord.z);
    return float4(c.rgb*gain.x,c.a);
}
