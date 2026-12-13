struct Params {
    vp: mat4x4f,
    shadow: mat4x4f,
    eye_time: vec4f,
    settings: vec4f,
    lamps: array<vec4f, 96>,
}
@group(0) @binding(0) var<uniform> p: Params;
@group(1) @binding(0) var sun_map: texture_depth_2d;
@group(1) @binding(1) var sun_filter: sampler_comparison;
struct V {
    @builtin(position) clip: vec4f,
    @location(0) pos: vec3f,
    @location(1) normal: vec3f,
    @location(2) local: vec3f,
    @location(3) color: vec4f,
}
struct Input {
    @location(0) unit: vec3f,
    @location(1) n: vec3f,
    @location(2) center: vec3f,
    @location(3) span: vec3f,
    @location(4) tint: vec4f,
}
@vertex fn caster(v:Input) -> @builtin(position) vec4f {
    return p.shadow * vec4f(v.center + v.unit*v.span,1.);
}
@vertex fn mesh(v:Input)->V {
    let w = v.center + v.unit*v.span;
    return V(p.vp*vec4f(w,1.),w,v.n,v.unit,v.tint);
}
fn visibility(w:vec3f)->f32{
    let c = p.shadow * vec4f(w,1.);
    let uv = c.xy*vec2f(.5,-.5)+.5;
    var light=0.;
    for(var i=-1;i<=1;i++){
        for(var j=-1;j<=1;j++){
            light+=textureSampleCompareLevel(sun_map,sun_filter,uv+vec2f(f32(i),f32(j))/2048.,c.z-.00045);
        }
    }
    return select(light/9.,1.,any(abs(c.xy)>vec2f(.999)));
}
@fragment fn shade(v:V)->@location(0) vec4f{
    let dir=normalize(vec3f(-.65,.8,-.38));
    let n=v.normal;
    let view=normalize(p.eye_time.xyz-v.pos);
    let sun=visibility(v.pos+n*.026);
    let night=p.settings.y;
    let edge=max(max(abs(v.local.x)*(1.-abs(n.x)),abs(v.local.y)*(1.-abs(n.y))),abs(v.local.z)*(1.-abs(n.z)));
    var albedo=v.color.xyz*(1.-.24*smoothstep(.90,.99,edge));
    if(v.color.w<0.){
        let road=abs(fract(v.pos.xz/3.)-.5);
        let paint=select(0.,1.,abs(abs(v.pos.x)-2.6)<.07 && road.y<.3);
        albedo=mix(albedo*(1.-.33*smoothstep(.485,.50,max(road.x,road.y))),vec3f(.91,.56,.11),paint);
    }
    let hemi=vec3f(.29,.38,.49)*(.55+.45*n.y);
    var rgb=albedo*(hemi*(1.-.75*night)+sun*max(0.,dot(n,dir))*vec3f(2.1,1.47,.96)*(1.-.92*night));
    rgb+=vec3f(.6,.45,.25)*sun*pow(max(dot(n,normalize(dir+view)),0.),32.);
    rgb+=v.color.xyz*max(v.color.w,0.);
    for(var i=0u;i<u32(p.settings.x);i++){
        let l=p.lamps[i];
        let delta=l.xyz-v.pos;
        let d2=dot(delta,delta)+.06;
        let ld=delta*inverseSqrt(d2);
        let spec=pow(max(0.,dot(n,normalize(view+ld))),32.);
        let lc=mix(vec3f(.12,.52,1.),vec3f(1.,.23,.035),l.w);
        rgb+=lc*(albedo*max(0.,dot(n,ld))+.18*spec)*13./(d2+1.);
    }
    let fog=mix(vec3f(.98,.63,.37),vec3f(.033,.074,.16),night);
    let haze=1.-exp(-.007*distance(v.pos,p.eye_time.xyz));
    let lit=mix(rgb,fog,haze);
    return vec4f(lit/(1.+lit),1.);
}
struct Billboard {
    @builtin(position) clip:vec4f,
    @location(0) uv:vec2f,
    @location(1) energy:f32,
}
fn rand(seed:u32)->f32{
    var n=seed*747796405u+2891336453u;
    n=((n>>((n>>28u)+4u))^n)*277803737u;
    return f32((n>>22u)^n)*2.3283064e-10;
}
@vertex fn dust(@builtin(vertex_index) iv:u32,@builtin(instance_index) k:u32)->Billboard{
    var corners=array<vec2f,6>(vec2f(-1.,-1.),vec2f(1.,-1.),vec2f(-1.,1.),vec2f(1.,-1.),vec2f(1.,1.),vec2f(-1.,1.));
    let uv=corners[iv];
    let t=p.eye_time.w;
    let a=rand(k*4u);
    let b=rand(k*4u+1u);
    let c=rand(k*4u+2u);
    let flame=rand(k*4u+3u);
    let w=vec3f((a-.5)*32.+sin(t*1.5+b*8.),.08+fract(b+t*.14)*12.,-c*37.+7.);
    var h=p.vp*vec4f(w,1.);
    let radius=select(.13+.24*flame,.022,flame>.82);
    h.x+=uv.x*radius;
    h.y+=uv.y*radius*p.settings.z;
    return Billboard(h,uv,flame);
}
@fragment fn spark(b:Billboard)->@location(0) vec4f{
    let falloff=max(0.,1.-dot(b.uv,b.uv));
    let a=falloff*falloff*select(.007,1.,b.energy>.82);
    return vec4f(vec3f(1.,.37,.07)*a,a);
}
