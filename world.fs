#version 330
in vec3 pos;
in vec3 normal;
in vec3 pigment;
in vec3 shadowUV;
out vec4 finalColor;
uniform sampler2D shadowMap;
uniform vec3 eye;
uniform vec2 hero;
uniform float time;
uniform vec3 ember;
uniform int shadows;

float fleck(vec2 p){
    vec3 v=fract(p.xyx*vec3(.1031,.11369,.13787));
    v+=dot(v,v.yzx+19.19);
    return fract((v.x+v.y)*v.z);
}
float basaltNoise(vec2 p){
    vec2 b=floor(p),s=fract(p);
    s=s*s*(3.-2.*s);
    return mix(mix(fleck(b),fleck(b+vec2(1,0)),s.x),
               mix(fleck(b+vec2(0,1)),fleck(b+1.),s.x),s.y);
}

float penumbra(float nl){
    if(shadows==0 || any(greaterThan(abs(shadowUV.xy-.5),vec2(.495)))) return 1.;
    vec2 pixel=1./vec2(textureSize(shadowMap,0));
    // Orthographic depth spans 1000 world units. Bias by the receiver slope.
    float d=shadowUV.z-.000024-.000074*(1.-nl);
    float sum=0.;
    for(int i=-1;i<=1;i++) for(int j=-1;j<=1;j++)
        sum+=step(d,texture(shadowMap,shadowUV.xy+pixel*vec2(i,j)).r);
    return sum/9.;
}
float sq(vec3 p){ return dot(p,p); }
void main(){
    vec3 N=normalize(normal),V=normalize(eye-pos);
    vec3 L=normalize(vec3(-19.,32.,12.));
    float nl=max(0.,dot(N,L));
    float key=penumbra(nl);
    float sky=.5+.5*N.y;
    float rim=pow(1.-clamp(dot(V,N),0.,1.),3.);
    float lumin=max(pigment.r,max(pigment.g,pigment.b));
    float metal=smoothstep(.08,.38,pigment.r-pigment.b);
    float emission=smoothstep(.89,.995,lumin);
    vec3 fill=mix(vec3(.21,.16,.29),vec3(.42,.53,.75),sky);
    vec3 c=pigment*(fill+vec3(1.,.88,.68)*key*nl*.77);
    float shine=max(0.,dot(normalize(L+V),N));
    c+=mix(vec3(.15,.2,.27),vec3(.6,.42,.23),metal)*pow(shine,30.)*key;
    c+=rim*(vec3(.26,.57,.76)*(.13+.62*max(0.,dot(N,normalize(vec3(.72,.3,-.64)))))+
             vec3(.62,.25,.12)*max(-N.x,0.));
    // Chiselled basalt: mineral veins below the inlaid brass and edge wear.
    if(pos.y<.002 && N.y>.5 && lumin<.46){
        vec2 q=pos.xz+vec2(pos.z*.4,0.);
        float grain=basaltNoise(q*3.)+.45*basaltNoise(q*13.)+.2*basaltNoise(q*40.);
        float vein=abs(sin(q.x*2.+grain*2.+basaltNoise(q*.43)*8.));
        c*=.67+.19*grain+.094*exp(-vein*11.);
        c*=1.-.28*smoothstep(.75,.99,max(abs(mod(pos.x,2.)-1.),abs(mod(pos.z,2.)-1.)));
    }
    // Light pools from the shrine, the god and the eight perimeter braziers.
    float z=-8.5+5.75*clamp(round((pos.z+8.5)/5.75),0.,3.);
    vec3 torch=vec3(abs(pos.x)-14.34,pos.y-2.36,pos.z-z);
    vec3 glow=ember*(.94+.08*sin(9.*time+z)+.06*sin(17.*time-z))/(1.+sq(torch)*.54);
    glow+=vec3(.03,.67,.85)/(1.+sq(pos-vec3(0,1.5,8))*.58);
    glow+=vec3(.54,.036,.14)/(1.+sq(pos-vec3(0,2,-9))*.14);
    glow+=vec3(.03,.29,.39)/(1.+sq(pos-vec3(hero.x,.52,hero.y))*2.);
    c+=glow*(pigment+.18);
    c=mix(c,max(c,pigment*1.23),emission);
    float haze=smoothstep(14.,32.,max(abs(pos.x),-pos.z));
    c=mix(c,vec3(.047,.105,.17),.75*haze);
    finalColor=vec4(c,1.);
}
