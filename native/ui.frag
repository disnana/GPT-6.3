#version 450
layout(set=0,binding=0) uniform sampler2D atlas;
layout(location=0) in vec2 uv;
layout(location=1) in vec4 color;
layout(location=2) flat in vec3 normal;
layout(location=3) flat in int material;
layout(location=0) out vec4 pixel;
layout(location=4) in vec3 eye;
layout(push_constant) uniform Camera {float time,yaw,pitch,scene,quality,glow,bank,focal,realistic,x,z,head,tilt;} pc;

vec3 rotateRoom(vec3 p){
    float s=sin(pc.tilt),c=cos(pc.tilt);
    p.yz=mat2(c,-s,s,c)*p.yz;
    s=sin(pc.head);c=cos(pc.head);
    p.xz=mat2(c,-s,s,c)*p.xz;
    return p;
}
vec3 fixture(vec3 delta,vec3 n,vec3 v,vec3 radiance,float rough){
    float d=dot(delta,delta);
    vec3 l=delta*inversesqrt(max(.001,d));
    vec3 h=normalize(l+v);
    float metallic=pow(max(0.,dot(h,n)),rough);
    return radiance*(max(0.,dot(l,n))+.7*metallic)/(1.+d);
}
vec3 deck(vec3 base,vec3 n){
    vec3 ray=rotateRoom(vec3(eye.xy/pc.focal,eye.z));
    vec3 p=ray+vec3(pc.x,1.62,pc.z);
    n=rotateRoom(n);
    vec3 v=-normalize(ray);
    bool hall=p.z< -5.;
    float ceilY=hall?5.75:3.04;
    float rail=hall?2.48:1.13;
    float side=hall?7.6:2.95;
    vec3 light=vec3(.05,.09,.15);
    for(int i=-1;i<=1;i+=2){
        float x=float(i);
        vec3 strip=vec3(x*rail,ceilY,p.z)-p;
        light+=fixture(strip,n,v,vec3(.75,.91,1.)*(hall?10.:3.3),24.);
        vec3 lamps=vec3(x*side,1.25,p.z)-p;
        vec3 col= x<0.?vec3(.12,.66,1.):vec3(1.,.44,.12);
        light+=fixture(lamps,n,v,col*2.4,16.)*(.58+.42*cos(1.57*p.z));
    }
    float corner=min(abs(abs(p.x)-side),min(p.y,ceilY-p.y));
    float ao=.58+.42*smoothstep(0.,.56,corner);
    float glare=pow(1.-clamp(dot(n,v),0.,1.),4.);
    vec3 ref=reflect(-v,n);
    float stripe=abs(abs(p.x+(ceilY-p.y)*ref.x/max(.01,ref.y))-rail);
    vec3 refl=vec3(.46,.76,1.)*exp(-stripe*2.5)*max(0.,ref.y);
    vec3 shaded=base*light*ao+(.1+.9*glare)*refl+.035*glare;
    return sqrt(shaded/(1.+shaded));
}
void main(){
    if(material==0){
        float coverage=uv.x<-.5?1.:textureLod(atlas,uv,0).r;
        pixel=vec4(color.rgb,color.a*coverage);
        return;
    }
    if(material==2){pixel=vec4(min(vec3(1.),color.rgb*1.4+.08),1);return;}
    if(material==3){
        vec2 seam=min(uv,1.-uv)/max(fwidth(uv),vec2(.0001));
        float px=min(seam.x,seam.y);
        vec3 painted=deck(color.rgb*color.rgb,normal);
        pixel=vec4(painted*(.55+.45*smoothstep(.0,.85,px))+.06*exp(-abs(px-1.1)*3.),1);
        return;
    }
    vec3 n=normal;
    vec3 l=normalize(vec3(.55,.83,-.35));
    vec3 v=normalize(vec3(.0,.0,-1.));
    float nv=max(.001,dot(n,v));
    float nl=max(0.,dot(n,l));
    vec3 h=normalize(v+l);
    vec3 base=color.rgb*color.rgb;
    float glass=step(.08,color.b-color.r)*step(.08,color.g-color.r)*step(.3,color.b);
    float rough=mix(.46,.19,glass);
    float a2=pow(rough,4.);
    float nh=max(0.,dot(n,h));
    float d=a2/(3.14159*pow(nh*nh*(a2-1.)+1.,2.));
    float k=pow(rough+1.,2.)*.125;
    float vis=.25/(mix(nv,1.,k)*mix(nl,1.,k));
    vec3 f0=mix(vec3(.045),base,.32);
    vec3 f=f0+(1.-f0)*pow(1.-dot(h,v),5.);
    vec3 sun=vec3(1.6,1.48,1.30)*nl*(base*.78+f*d*vis);
    vec3 r=reflect(-v,n);
    float rim=pow(1.-nv,3.);
    vec3 env=mix(vec3(.11,.17,.27),vec3(.36,.48,.65),n.y*.5+.5);
    vec3 sky=vec3(.32,.55,.85)*(.22+1.45*exp(-abs(r.y+.32)*8.));
    vec3 light=sun+env*base+sky*(f0+rim*.48);
    vec2 edge=min(uv,1.-uv)/max(fwidth(uv),vec2(.0001));
    float px=min(edge.x,edge.y);
    light*=.48+.52*smoothstep(0.,.95,px);
    light+=.052*nl*exp(-abs(px-1.15)*3.);
    pixel=vec4(sqrt(light/(.91+light*.58)),1);
}
