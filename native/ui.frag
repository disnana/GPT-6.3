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
    // Ship mesh. The colour palette separates enamel, titanium and blue
    // glazing. Iron is blue-grey too, but its green/red gap is only .094.
    float glass=smoothstep(.12,.19,color.g-color.r)*smoothstep(.17,.28,color.b-color.r);
    float metal=(1.-glass)*(1.-smoothstep(.57,.82,color.r))*smoothstep(.02,.16,color.b-color.r);
    vec3 base=color.rgb*color.rgb;
    vec2 dx=dFdx(uv),dy=dFdy(uv);
    vec2 du=vec2(dx.x,-dy.x),dv=vec2(dx.y,-dy.y);
    vec2 width=sqrt(vec2(dot(du,du),dot(dv,dv)));
    vec2 size=1./max(width,vec2(.00001));
    vec2 edge=min(uv,1.-uv);
    vec2 dist=edge*size;
    float px=min(dist.x,dist.y);
    // Non-panel geometry has constant UVs. Fade the bevel and clear coat
    // curvature on narrow or distant plates before they become subpixel.
    float span=min(size.x,size.y);
    float panel=smoothstep(3.,20.,span)*step(.00001,min(width.x,width.y));
    vec3 n=normal;
    float fastener=0.;
    if(panel>0.){
        vec2 bevel=(1.-smoothstep(vec2(.3),vec2(2.4),dist))*sign(uv-.5);
        vec2 slope=(uv-.5)*mix(.18,.48,glass)+bevel*.36;
        vec2 grad=(du*size.x*slope.x+dv*size.y*slope.y)*panel;
        n=normalize(n+vec3(grad,0.));
        float fine=smoothstep(32.,82.,span)*smoothstep(.35,1.65,pc.quality)*(1.-glass);
        if(fine>0.){
            // Recessed maintenance strip with four captive fasteners.
            float rail=abs(edge.x-.105)*size.x;
            float line=abs(edge.y-.14)*size.y;
            float inset=min(rail,line);
            vec2 offset=(edge-vec2(.058,.081))*size;
            float bolt=length(offset);
            fastener=(1.-smoothstep(1.,2.,bolt))*fine;
            float recess=(1.-smoothstep(.08,1.,inset))*fine;
            base*=1.-.20*recess-.09*fine*(1.-smoothstep(.09,.12,edge.x));
        }
    }
    vec3 l=normalize(vec3(.55,.83,-.35));
    float nv=max(.001,-n.z),nl=max(0.,dot(n,l));
    vec3 h=normalize(l-vec3(0,0,1));
    float rough=.39-.09*metal-.17*glass;
    float a2=rough*rough; a2*=a2;
    float nh=max(0.,dot(n,h));
    float den=nh*nh*(a2-1.)+1.;
    float d=a2/(3.14159*den*den);
    float k=(rough+1.)*(rough+1.)*.125;
    float vis=.25/(mix(nv,1.,k)*mix(nl,1.,k));
    vec3 f0=mix(vec3(.047),base,.18+.46*metal);
    vec3 sun=vec3(1.76,1.56,1.31)*nl*(base*(.69-.23*metal-.37*glass)+f0*d*vis);
    vec3 r=reflect(vec3(0.,0.,1.),n);
    float rim=1.-nv;
    rim=rim*rim*rim;
    // The planet limb reflects as a soft blue band under the warm key.
    float horizon=abs(dot(r,vec3(.235,.96,.147))+.28);
    float band=1./(1.+horizon*horizon*(52.+180.*metal+560.*glass));
    vec3 env=mix(vec3(.045,.079,.15),vec3(.24,.34,.51),n.y*.5+.5);
    vec3 sky=vec3(.24,.48,.86)*(.13+band*(3.1+1.35*glass));
    // Broad reflected light behind the wing and a narrower edge glint.
    float bounce=max(0.,dot(r,vec3(-.806,.514,-.292)));
    bounce*=bounce; bounce*=bounce; bounce*=bounce;
    sky+=vec3(.78,.92,1.)*bounce*(.32+1.55*bounce*bounce);
    vec3 light=sun+env*base+sky*(f0+rim*.52+.18*glass);
    light+=vec3(.26,.55,.92)*rim*(.12+.32*max(0.,-n.x));
    light*=1.-(.27+.44*panel)*(1.-smoothstep(.0,1.,px))-.55*fastener;
    light+=(.026+.085*nl)*panel*(1.-smoothstep(0.,.82,abs(px-1.28)));
    pixel=vec4(sqrt(light/(.94+light*.61)),1);
}
