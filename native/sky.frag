#version 450
layout(location=0) in vec2 uv;
layout(location=0) out vec4 outColor;
layout(push_constant) uniform Sky { float time,yaw,pitch,scene,quality,glow,bank; } pc;

// A repeating 2D lattice. Rotate the domain between octaves to hide axes.
vec3 hash(vec2 p) {
    vec3 q=fract(p.xyx*vec3(.1031,.1030,.0973));
    q+=dot(q,q.yzx+33.33);
    return fract((q.xxy+q.yzz)*q.zyx);
}
float field(vec2 p) {
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    vec4 x=dot(i,vec2(1.,137.))+vec4(0.,1.,137.,138.);
    x=fract(x*.1031);
    x*=x+33.33;
    x=fract(x*(x+x));
    return mix(mix(x.x,x.y,f.x),mix(x.z,x.w,f.x),f.y);
}
float clouds(vec2 p) {
    const mat2 spin=mat2(1.61,1.29,-1.29,1.61);
    float h=field(p)*.51;
    p=spin*p; h+=field(p)*.26;
    // Replace omitted octaves by their mean. Broad land and cloud masses
    // survive a detail change without regenerating the planet.
    if(pc.quality<.5) return h+.115;
    p=spin*p; h+=field(p)*.13;
    if(pc.quality<1.5) return h+.05;
    p=spin*p; h+=field(p)*.066;
    return h+.034*field(spin*p);
}

vec3 sparks(vec2 p,float size,float rarity) {
    vec3 r=hash(floor(p));
    vec2 v=(fract(p)-.15-.7*r.xy)*size;
    float intensity=smoothstep(rarity,1.,r.z);
    float d=dot(v,v);
    float core=exp(-d);
    float spikes=pc.quality<.5 ? 0. : pc.glow*exp(-abs(v.x*v.y)*4.-d*.07);
    return mix(vec3(.52,.72,1.),vec3(1.,.82,.65),r.x)*
           intensity*(core+spikes*.24*intensity);
}

vec3 star_chart(vec2 a,float band) {
    vec3 stars=sparks(a*23.,23.,.87)*1.12;
    if(pc.quality<.5) return stars;
    stars+=sparks(a*82.,14.,.78)*(.39+.52*band);
    if(pc.quality>1.5) stars+=sparks(a*8.,39.,.82)*1.65;
    return stars;
}

vec3 galaxy(vec3 d) {
    vec2 p=vec2(d.x+.41*d.z,d.y-.23*d.z);
    float lanes=d.y-.47*d.x-.067*d.z;
    float dust=clouds(p*4.8+4.);
    float gas=pc.quality<.5 ? field(p*13.+dust*.83) : clouds(p*13.+dust*.83);
    float w=abs(lanes+.59*(dust-.5)+.13*(gas-.5));
    float band=exp(-w*6.5);
    float knots=smoothstep(.22,.83,gas);
    vec3 ink=mix(vec3(.066,.24,.48),vec3(.45,.19,.28),smoothstep(.4,.69,dust));
    vec3 sky=vec3(.008,.017,.043);
    sky+=ink*(band+.07)*knots*(.31+dust);
    sky+=vec3(.23,.37,.55)*exp(-w*25.)*knots*knots;
    // Integral star cells close at the longitude seam; blend to a polar chart.
    float pole=smoothstep(.79,.91,abs(d.y));
    if(pole<1.) {
        vec2 a=vec2(atan(d.x,d.z)*.95492966,asin(d.y));
        sky+=(1.-pole)*star_chart(a,band);
    }
    if(pole>0.) sky+=pole*star_chart(d.xz+sign(d.y)*12.,band);
    return sky;
}

vec3 ocean(vec3 n) {
    float drift=pc.time*.006;
    vec2 p=n.xy*1.64/(1.+n.z)+vec2(.35,-.14);
    p+=vec2(drift,0.);
    float grain=mix(.5,field(490.*p),smoothstep(.06,.49,n.z));
    float plate=clouds(7.*p+1.7);
    float shelf=smoothstep(.43,.55,plate);
    float land=smoothstep(.53,.556,plate+grain*.023);
    vec3 sea=mix(vec3(.009,.072,.164),vec3(.035,.31,.43),shelf*shelf);
    vec3 rock=mix(vec3(.073,.133,.124),vec3(.41,.36,.26),plate*grain);
    vec3 surface=mix(sea,rock,land);
    vec2 air=p*13.+vec2(drift,0.);
    float swirl=clouds(air*.67);
    air+=vec2(swirl,-swirl)*2.7;
    float haze=clouds(air*3.);
    float wisp=pc.quality<.5 ? .5 : mix(.5,clouds(air*12.),smoothstep(.08,.45,n.z));
    float cloud=smoothstep(.41,.72,.41*swirl+.36*haze+.23*wisp);
    surface=mix(surface,vec3(.65,.79,.89)*(.44+wisp),cloud);
    float sun=dot(n,normalize(vec3(-.45,-.82,-.49)));
    float day=smoothstep(-.24,.68,sun);
    float rim=1.-n.z;
    vec3 night=vec3(1.,.54,.19)*smoothstep(.89,.99,grain)*land*(1.-cloud)*(1.-day);
    return surface*(day+.075)+night+vec3(.04,.28,.62)*rim*(.4+.6*day);
}

vec3 giant(vec3 n) {
    float lat=dot(n,normalize(vec3(.40,1.,.08)));
    vec2 p=vec2(n.x+.6*n.z+pc.time*.002,lat);
    float eddy=clouds(p*11.)-.5;
    float band=lat+.024*eddy;
    float strata=clouds(vec2(p.x*2.,band*17.))+.13*sin(band*116.)+.06*sin(band*490.);
    vec3 amber=mix(vec3(.32,.074,.035),vec3(1.,.70,.35),smoothstep(.17,.75,strata));
    return mix(amber,vec3(1.,.88,.70),smoothstep(.7,.9,strata))*
           (.33+.67*smoothstep(-.1,.88,dot(n,vec3(-.4,-.85,-.37))))*(.95+eddy*.42);
}

vec3 moon(vec2 p) {
    vec3 n=vec3(p,sqrt(max(0.,1.-dot(p,p))));
    float sun=max(0.,dot(n,normalize(vec3(.94,.47,-.34))));
    float basalt=.39+.6*clouds(n.xy*5.+n.z)+.18*field(p*35.);
    return vec3(.017,.028,.061)+vec3(.71,.79,.87)*basalt*sun+
           vec3(.07,.14,.22)*exp(-n.z*7.);
}

void main() {
    bool menu=pc.scene<.5;
    vec2 screen=(uv-.5)*vec2(1600.,900.);
    vec3 ray=normalize(vec3(screen.x,-screen.y,730.));
    if(!menu) {
        float c=cos(pc.bank),s=sin(pc.bank);
        ray.xy=mat2(c,s,-s,c)*ray.xy;
        c=cos(pc.pitch); s=sin(pc.pitch);
        ray.yz=mat2(c,-s,s,c)*ray.yz;
        c=cos(pc.yaw); s=sin(pc.yaw);
        ray.xz=mat2(c,-s,s,c)*ray.xz;
    }
    vec2 p=screen+vec2(800.,450.);
    vec2 world=(p-vec2(1710.,1130.))/1130.;
    vec2 lunar=(p-vec2(693.,192.))/53.;
    vec2 light=(p-vec2(1161.,135.))/900.;
    if(!menu) {
        const vec3 axis=normalize(vec3(.83,-.87,.43));
        vec3 right=normalize(cross(vec3(0.,1.,0.),axis));
        vec3 down=cross(right,axis);
        world=dot(ray,axis)>0.?vec2(dot(ray,right),dot(ray,down))/.87:vec2(3.);
        lunar=ray.z>0.?(ray.xy*vec2(1.,-1.)-vec2(-.23,-.36))/.062:vec2(3.);
        vec3 sun=normalize(vec3(.73,.31,.83));
        vec3 delta=ray-sun;
        light=vec2(length(delta.xz),delta.y);
    }
    float edge=length(world)-1.;
    vec3 col;
    if(edge<0.) {
        vec3 n=vec3(world,sqrt(max(0.,1.-dot(world,world))));
        if(pc.scene>2.5) {
            float terrain=clouds(n.xy*12.+n.z);
            col=vec3(.034,.016,.09)+terrain*vec3(.054,.037,.10);
        } else if(pc.scene>1.5) col=giant(n);
        else col=ocean(n);
    } else if(dot(lunar,lunar)<1.) {
        col=moon(lunar);
    } else {
        col=galaxy(ray);
    }
    // Keep the sun disc and the physical atmosphere visible at zero bloom.
    float halo=.36+.64*pc.glow;
    float height=abs(edge);
    if(pc.scene>2.5) {
        col*=vec3(1.45,.86,1.18);
        float rays=pc.quality<.5 ? .5 : field(vec2(atan(world.y,world.x+.000001)*18.,height*2.));
        col+=vec3(.51,.086,.92)*halo*exp(-height*27.)*(1.+rays*rays);
    } else if(pc.scene>1.5) {
        if(edge>=0.) col=col.bgr*vec3(1.12,.81,.87);
        col+=vec3(.95,.33,.064)*halo*exp(-height*36.);
    } else col+=vec3(.045,.31,.69)*halo*exp(-height*36.);
    col+=vec3(.36,.76,1.)*exp(-height*253.);
    col+=vec3(.61,.85,1.)*pc.glow*exp(-height*810.);
    float dist=length(light);
    col+=vec3(1.,.83,.54)*(.011*pc.glow/(dist+.001)+2.*exp(-dist*78.));
    col+=vec3(.57,.82,1.)*pc.glow*exp(-abs(light.y)*560.-dist*8.);
    if(menu) col*=.22+.78*smoothstep(.12,.51,uv.x);
    outColor=vec4(col,1.);
}
