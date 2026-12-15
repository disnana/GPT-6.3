#version 450
layout(location=0) in vec2 uv;
layout(location=0) out vec4 outColor;
layout(push_constant) uniform Sky {
    float time,yaw,pitch,scene,quality,glow,bank,focal,realistic;
    float eyeX,eyeZ,headYaw,headPitch,driveYaw,drivePitch,drive,motion;
} pc;

// Uniform for the entire frame. Every optional layer first fades from zero;
// work can then be skipped at zero weight without a brightness discontinuity.
float medium=0., high=0., detail=0.;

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
float clouds(vec2 p, out float coarse) {
    const mat2 spin=mat2(1.61,1.29,-1.29,1.61);
    float h=field(p)*.51;
    p=spin*p; h+=field(p)*.26;
    // Replace omitted octaves by their mean. Broad land and cloud masses
    // survive a detail change without regenerating the planet.
    coarse=h+.115;
    if(medium==0.) return h+.115;
    p=spin*p; h+=field(p)*.13;
    if(medium==1. && high==0.) return h+.05;
    if(high==0.) return mix(coarse,h+.05,medium);
    float mid=h+.05;
    p=spin*p; h+=field(p)*.066;
    if(detail==0.) return mix(mid,h+.017,high);
    return mix(mid,mix(h+.017,h+.034*field(spin*p),detail),high);
}
float clouds(vec2 p) {
    float coarse;
    return clouds(p,coarse);
}

vec3 sparks(vec2 p,float size,float rarity) {
    vec3 r=hash(floor(p));
    vec2 v=(fract(p)-.15-.7*r.xy)*size;
    float intensity=smoothstep(rarity,1.,r.z);
    float d=dot(v,v);
    float core=exp(-d);
    float spikes=medium==0. ? 0. : medium*pc.glow*exp(-abs(v.x*v.y)*4.-d*.07);
    return mix(vec3(.52,.72,1.),vec3(1.,.82,.65),r.x)*
           intensity*(core+spikes*.24*intensity);
}

// Filter each stellar core in angular space. As the camera zooms out,
// spread its light over a whole pixel instead of losing it between samples.
vec3 stellar(vec2 p,float footprint,float cutoff) {
    vec3 seed=hash(floor(p));
    vec2 offset=fract(p)-.2-.6*seed.xy;
    float magnitude=smoothstep(cutoff,1.,seed.z);
    float radius=.023+.033*magnitude*magnitude;
    float variance=radius*radius+.68*footprint*footprint;
    float energy=radius*radius/variance;
    float d=dot(offset,offset)/variance;
    vec3 tint=mix(vec3(.73,.86,1.),vec3(1.,.87,.71),seed.x);
    return tint*energy*magnitude*(exp(-d)+pc.glow*.082*exp(-.14*d));
}
vec3 starlight(vec2 a,float band,float pixel) {
    vec3 s=stellar(a*36.,36.*pixel,.85);
    if(medium>0.) s+=medium*.55*stellar(a*68.,68.*pixel,.86-.19*band);
    if(high>0.) s+=high*1.27*stellar(a*17.,17.*pixel,.93);
    return s;
}

// A narrow crescent. Forward scattering warms the terminator through the
// long air path; a rough water surface reflects sunlight through cloud gaps.
vec3 coast(vec3 n) {
    const vec3 lightDir=normalize(vec3(-.48,-.89,-.52));
    vec2 p=n.xy*1.64/(1.+n.z)+vec2(.35,-.14);
    p.x+=pc.time*.00054;
    float rough=field(p*155.);
    float landform=clouds(7.*p+1.7)+.037*(rough-.5);
    float shelf=smoothstep(.46,.56,landform);
    float land=smoothstep(.536,.551,landform);
    vec3 oceanColor=mix(vec3(.012,.084,.22),vec3(.048,.45,.54),shelf*shelf);
    vec3 continent=mix(vec3(.086,.215,.122),vec3(.49,.38,.24),smoothstep(.5,.8,landform));
    vec3 ground=mix(oceanColor,continent*(.64+.43*rough),land);
    vec2 air=p*10.+vec2(pc.time*.007,0.);
    // Use invariant large-scale weather for advection; changing detail
    // must not move fine clouds across the surface.
    float wind;
    float weather=clouds(air*.86,wind);
    air+=vec2(-1.,.74)*(wind-.5)*1.63;
    float billows=clouds(air*3.5);
    float cirrus=.5;
    float wisps=smoothstep(.28,1.,pc.quality);
    if(wisps>0.) cirrus=mix(.5,clouds(air*8.8),wisps*smoothstep(.14,.62,n.z));
    float vapor=.39*weather+.38*billows+.23*cirrus;
    float cover=smoothstep(.456,.68,vapor);
    float incidence=dot(n,lightDir);
    // Reproject the dominant cloud layer towards the sun. A single shifted
    // octave supplies the penumbra; the high frequencies stay on the clouds.
    float day=smoothstep(-.08,.53,incidence);
    float penumbra=0.;
    if(medium>0.) {
        vec2 slip=(lightDir.xy-incidence*n.xy)*.38/(.34+max(0.,incidence));
        float shadow=field(air*3.5+slip);
        penumbra=medium*smoothstep(.49,.70,.39*weather+.38*shadow+.23*cirrus);
    }
    float sunset=smoothstep(-.08,.14,incidence);
    vec3 daylight=mix(vec3(1.,.46,.18),vec3(1.,.98,.967),sunset);
    float halfAngle=max(dot(n,normalize(lightDir+vec3(0.,0.,1.))),0.);
    float glint=pow(halfAngle,156.)*(.79+.32*rough)+.16*pow(halfAngle,22.);
    ground+=vec3(1.,.87,.69)*glint*(1.-land);
    ground*=1.-.48*penumbra;
    // High clouds remain sunlit beyond the ground terminator.
    vec3 cloudLight=mix(vec3(1.,.36,.14),vec3(.91,.963,1.),sunset);
    vec3 skyCloud=cloudLight*(.27+.67*billows+.41*cirrus);
    skyCloud*=sqrt(smoothstep(-.18,.40,incidence));
    vec3 surface=mix(ground*daylight*sqrt(day),skyCloud,cover);
    float grazing=1.-n.z;
    float path=grazing*grazing;
    float dusk=smoothstep(-.24,.12,incidence);
    vec3 airLight=mix(vec3(.085,.23,.62),vec3(.13,.49,1.),day);
    vec3 scatter=airLight*(.045+.60*path)*dusk;
    scatter+=vec3(.27,.11,.041)*dusk*(1.-day)*(.24+path);
    float city=0.;
    if(high>0.)
        city=high*smoothstep(.76,.95,rough)*smoothstep(.55,.66,field(p*47.))*land*(1.-cover);
    vec3 night=vec3(.88,.53,.22)*city*(1.-day)+ground*vec3(.023,.04,.084);
    return surface*(1.-.42*path)+scatter+night;
}

const vec3 poleDir=normalize(vec3(.32,1.,-.12));
const vec3 solarDir=normalize(vec3(-.74,.21,.72));

// Share the two main divisions and the feathered edges between the visible
// rings and their shadow on the atmosphere.
float ringCoverage(float r,float fine,float coarse) {
    float gaps=mix(1.,smoothstep(.014,.032,abs(r-1.74)),coarse);
    gaps*=mix(1.,smoothstep(.003,.011,abs(r-2.04)),fine);
    return gaps*smoothstep(1.16,1.47,r)*(1.-smoothstep(2.03,2.19,r));
}

vec3 gasWorld(vec3 n,float limb,float footprint) {
    float lat=dot(n,poleDir);
    const vec3 east=normalize(vec3(1.,-.32,0.));
    vec2 equator=vec2(dot(n,east),dot(n,cross(poleDir,east)));
    float lon=equator.x+pc.time*.001;
    // Zonal shear rolls adjacent bands in opposite directions. Attenuate
    // narrow belts when the planet is small or viewed near the limb.
    float fine=1.-smoothstep(.006,.026,footprint/(.3+limb));
    vec2 p=vec2(lon,lat);
    // A warm anticyclone twists the bands around an elliptical eye.
    float rotation=1.14+pc.time*.001;
    vec2 tangent=vec2(cos(rotation),sin(rotation));
    vec2 storm=vec2(dot(equator,tangent)*4.8,(lat-.36)*13.);
    float d=dot(equator,vec2(-tangent.y,tangent.x))>0.?dot(storm,storm):5.;
    float eye=1.-smoothstep(.12,1.,d);
    float swirl=1.-smoothstep(0.,4.,d);
    vec2 warp=storm*swirl;
    p+=vec2(warp.y-warp.x,-warp.x-warp.y)*vec2(.1,.077);
    float turbulence=clouds(p*vec2(5.,13.))-.5;
    float y=p.y+.055*turbulence;
    float shear=sin(43.*y);
    float cells=clouds(vec2(p.x*7.+.66*shear,y*28.));
    float belt=y+.022*(cells-.5);
    float density=.25*sin(22.*belt)+.19*sin(53.*belt)+.11*fine*sin(127.*belt);
    float filament=.07*fine*sin(218.*belt+3.*turbulence);
    float tint=smoothstep(.07,.92,cells+density+filament);
    vec3 cloud=mix(vec3(.41,.16,.092),vec3(1.,.83,.63),tint);
    cloud+=vec3(.26,.19,.12)*swirl*(1.-eye);
    cloud=mix(cloud,vec3(.94,.36,.17)*(.87+.37*turbulence),eye);
    cloud=mix(cloud,vec3(.45,.52,.57),smoothstep(.63,.97,abs(lat))*.69);
    float incidence=dot(n,solarDir);
    // Trace from the cloud top to the equatorial plane along the light ray.
    float t=-lat/dot(poleDir,solarDir);
    float shadow=0.;
    if(t>0. && t<3.) {
        float r=length(n+t*solarDir);
        // Grazing sunlight compresses the gaps to a fraction of a pixel.
        float blur=footprint/abs(dot(poleDir,solarDir));
        shadow=.8*ringCoverage(r,1.-smoothstep(.005,.035,blur),1.-smoothstep(.01,.08,blur));
    }
    float sunlight=sqrt(smoothstep(-.075,.85,incidence))*(1.-shadow);
    float grazing=1.-limb;
    vec3 ambient=vec3(.084,.106,.15)+vec3(.086,.065,.044)*(1.-abs(lat));
    vec3 haze=vec3(1.,.62,.32)*grazing*grazing*(.03+.31*sunlight);
    return cloud*(ambient+sunlight)+haze;
}

// Intersect a tilted equatorial sheet. Reject points behind the projected
// sphere and dim those in the planet's cylindrical shadow.
vec3 ringSystem(vec3 ray,vec3 axis,vec3 base,float edge,float pixel,float radius) {
    float denom=dot(poleDir,ray);
    if(abs(denom)<.001) return base;
    float t=dot(poleDir,axis)/denom;
    if(t<0. || (edge<0. && t>dot(axis,ray))) return base;
    vec3 p=(t*ray-axis)/radius;
    float r=length(p);
    if(r<1.16 || r>2.19) return base;
    float footprint=pixel*t/(abs(denom)*radius);
    float fine=1.-smoothstep(.009,.05,footprint);
    float dust=.51+.35*field(vec2(r*22.,.49));
    if(medium>0.) dust+=medium*(.06+fine*(.10*sin(115.*r)+.12*(field(vec2(r*109.,.34))-.5)));
    float alpha=ringCoverage(r,fine,1.)*dust;
    float shadow=length(p-solarDir*min(0.,dot(solarDir,p)));
    vec3 warm=mix(vec3(.55,.43,.31),vec3(.98,.92,.83),dust);
    return mix(base,warm*(.18+.75*smoothstep(.96,1.04,shadow)),alpha);
}

vec3 star_chart(vec2 a,float band,float pixel) {
    if(pc.realistic>.5) return starlight(a,band,pixel);
    vec3 stars=sparks(a*23.,23.,.87)*1.12;
    if(medium==0.) return stars;
    stars+=medium*sparks(a*82.,14.,.78)*(.39+.52*band);
    if(high>0.) stars+=high*sparks(a*8.,39.,.82)*1.65;
    return stars;
}

vec3 galaxy(vec3 d,float pixel) {
    vec2 p=vec2(d.x+.41*d.z,d.y-.23*d.z);
    float lanes=d.y-.47*d.x-.067*d.z;
    float coarse;
    float dust=clouds(p*4.8+4.,coarse);
    vec2 q=p*13.+(pc.realistic>.5?coarse:dust)*.83;
    float gas=field(q);
    if(medium>0.) gas=mix(gas,clouds(q),medium);
    float w=abs(lanes+.59*(dust-.5)+.13*(gas-.5));
    float band=exp(-w*6.5);
    float knots=smoothstep(.22,.83,gas);
    vec3 ink=mix(vec3(.066,.24,.48),vec3(.45,.19,.28),smoothstep(.4,.69,dust));
    vec3 sky=vec3(.008,.017,.043);
    sky+=ink*(band+.07)*knots*(.31+dust);
    sky+=vec3(.23,.37,.55)*exp(-w*25.)*knots*knots;
    if(pc.realistic>.5)
        sky=mix(sky,vec3(dot(sky,vec3(.27,.58,.15))),.54)*vec3(.47,.51,.57);
    // Integral star cells close at the longitude seam; blend to a polar chart.
    float pole=smoothstep(.79,.91,abs(d.y));
    if(pole<1.) {
        vec2 a=vec2(atan(d.x,d.z)*.95492966,asin(d.y));
        sky+=(1.-pole)*star_chart(a,band,pixel);
    }
    if(pole>0.) sky+=pole*star_chart(d.xz+sign(d.y)*12.,band,pixel);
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
    float wisp=medium==0. ? .5 : mix(.5,clouds(air*12.),medium*smoothstep(.08,.45,n.z));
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

vec3 background(out vec3 ray,out float pixel) {
    medium=smoothstep(0.,1.,pc.quality);
    high=smoothstep(1.,2.,pc.quality);
    detail=smoothstep(1.35,2.,pc.quality);
    bool menu=pc.scene<.5;
    vec2 screen=(uv-.5)*vec2(1600.,900.);
    bool natural=pc.realistic>.5;
    bool ringed=natural && pc.scene>1.5 && pc.scene<2.5;
    bool eclipsed=natural && pc.scene>2.5;
    ray=normalize(vec3(screen.x,-screen.y,pc.focal));
    pixel=length(dFdy(ray));
    if(!menu) {
        float c=cos(pc.bank),s=sin(pc.bank);
        ray.xy=mat2(c,s,-s,c)*ray.xy;
        c=cos(pc.pitch); s=sin(pc.pitch);
        ray.yz=mat2(c,-s,s,c)*ray.yz;
        c=cos(pc.yaw); s=sin(pc.yaw);
        ray.xz=mat2(c,-s,s,c)*ray.xz;
    }
    // The fractional scene component carries the eased cruise distance.
    // Keep a finite projected radius through the fade, then skip all local
    // bodies in the shared deep-space region on both sides of a zone change.
    float travel=menu?0.:clamp(fract(pc.scene)*2.5,0.,1.);
    float fade=smoothstep(.64,.995,travel);
    if(fade>=1.) return galaxy(ray,pixel);
    float scale=(1.-.94*travel)/(1.+3.*travel);
    vec2 p=screen+vec2(800.,450.);
    vec2 world=(p-vec2(1710.,1130.))/1130.;
    vec2 lunar=(p-vec2(693.,192.))/53.;
    vec2 light=(p-vec2(1161.,135.))/900.;
    vec3 axis=ringed?normalize(vec3(.78,-.32,1.)):normalize(vec3(.83,-.87,.43));
    if(eclipsed) axis=normalize(vec3(.49,-.078,1.));
    if(!menu) {
        vec3 right=normalize(cross(vec3(0.,1.,0.),axis));
        vec3 down=cross(right,axis);
        world=dot(ray,axis)>0.?vec2(dot(ray,right),dot(ray,down))/(scale*(ringed?.445:(eclipsed?.452:.87))):vec2(3.);
        lunar=ray.z>0.?(ray.xy*vec2(1.,-1.)-vec2(-.23,-.36))/(.062*scale):vec2(3.);
        vec3 sun=ringed?solarDir:normalize(vec3(.73,.31,.83));
        if(eclipsed) {
            // Just behind the northwest limb, a grazing sunrise.
            float limb=.45*scale;
            sun=normalize(axis*sqrt(1.-limb*limb)-(.8*right+.6*down)*limb);
        }
        vec3 delta=ray-sun;
        light=vec2(length(delta.xz),delta.y)/scale;
    }
    float edge=length(world)-1.;
    // Reuse the unmodified background for fading the local lighting, rings
    // and sector colour grade. Avoid sampling stars behind opaque surfaces.
    bool body=edge<0. || dot(lunar,lunar)<1.;
    vec3 stars=vec3(0.);
    if(!body || fade>0.) stars=galaxy(ray,pixel);
    vec3 col=stars;
    if(edge<0.) {
        vec3 n=vec3(world,sqrt(max(0.,1.-dot(world,world))));
        if(pc.scene>2.5) {
            float terrain=clouds(n.xy*12.+n.z);
            col=vec3(.034,.016,.09)+terrain*vec3(.054,.037,.10);
        } else if(ringed) {
            // Recover the near sphere intersection in the ring frame so
            // cloud latitude and the shadow track the equator at every zoom.
            float radius=.445*scale;
            vec3 normal=(ray*dot(axis,ray)-axis)/radius-ray*n.z;
            col=gasWorld(normal,n.z,pixel/radius);
        } else if(pc.scene>1.5) col=giant(n);
        else col=natural?coast(n):ocean(n);
    } else if(dot(lunar,lunar)<1.) {
        col=moon(lunar);
    }
    // Keep the sun disc and the physical atmosphere visible at zero bloom.
    float halo=.36+.64*pc.glow;
    float height=abs(edge);
    if(natural) {
        float phase=smoothstep(-.3,.9,dot(world,vec2(-.48,-.89)));
        vec3 haze=vec3(.13,.42,.91);
        if(ringed) {
            haze=vec3(.97,.61,.32);
            phase=smoothstep(-.15,.72,dot(world,vec2(-.96,-.25)));
        }
        if(pc.scene>2.5) {
            haze=vec3(.44,.21,.87);
            phase=1.;
        }
        // Rayleigh blue halo under a thin, nearly white aerosol layer.
        col+=haze*(.047+.52*phase)*exp(-height*64.)*halo;
        col+=mix(haze,vec3(1.),.48)*(.15+.67*phase)*exp(-height*335.);
        if(ringed) col=ringSystem(ray,axis,col,edge,pixel,.445*scale);
        float separation=length(light);
        vec3 sunlight=vec3(1.,.91,.76);
        float visible=eclipsed?smoothstep(-pixel,pixel,edge*.452*scale):1.;
        if(eclipsed && edge>0. && edge<.8) {
            float rays=medium==0. ? .5 : mix(.5,clouds(normalize(world)*8.+edge*.48),medium);
            col+=vec3(.34,.22,.57)*exp(-edge*10.)*(.25+1.7*rays*rays)*halo;
        }
        col+=sunlight*(1.-smoothstep(.010,.012,separation))*visible;
        col+=sunlight*pc.glow*mix(.31,1.,visible)*(.72*exp(-separation*61.)+.12*exp(-separation*12.));
    } else {
        if(pc.scene>2.5) {
            col*=vec3(1.45,.86,1.18);
            float rays=medium==0. ? .5 : mix(.5,field(vec2(atan(world.y,world.x+.000001)*18.,height*2.)),medium);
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
    }
    if(menu) col*=.22+.78*smoothstep(.12,.51,uv.x);
    return mix(col,stars,fade);
}

// Photon trails on a cylinder. Wrap lane IDs at the angular seam and filter
// the width in pixel space to avoid sparkle near the vanishing points.
vec3 slipstream(vec2 coord,float lanes,float footprint,float thrust) {
    vec2 cell=vec2(coord.x*lanes,coord.y);
    vec3 seed=hash(vec2(mod(floor(cell.x),lanes),floor(cell.y)));
    vec2 delta=fract(cell)-vec2(.18+.64*seed.x,.22+.35*seed.y);
    float width=.019+.028*seed.z;
    float filterWidth=footprint*lanes*.159155;
    float variance=width*width+filterWidth*filterWidth*.33;
    float across=delta.x*delta.x/variance;
    float len=delta.y<0.?.017:.025+(.13+.18*seed.x)*thrust;
    float along=delta.y/len;
    float d=across+along*along;
    float intensity=smoothstep(.4,.97,seed.z)*width*inversesqrt(variance);
    vec3 tint=mix(vec3(.26,.47,1.),vec3(.48,1.,.98),seed.y);
    float core=exp(-d);
    return intensity*(core*(tint+.57*exp(-abs(delta.y)*40.))+.24*pc.glow*tint*exp(-.15*d));
}

vec3 hyperspace(vec3 sky,vec3 ray,float pixel) {
    // Undo the ship heading, retaining the viewer's independent look and roll.
    // Along a side window the particles pass laterally; astern they converge.
    float c=cos(pc.driveYaw),s=sin(pc.driveYaw);
    ray.xz=mat2(c,s,-s,c)*ray.xz;
    c=cos(pc.drivePitch); s=sin(pc.drivePitch);
    ray.yz=mat2(c,s,-s,c)*ray.yz;
    float radial=length(ray.xy);
    if(radial<.024) return sky;
    vec2 spoke=ray.xy/radial;
    float angle=atan(spoke.y,spoke.x)*.159154943;
    float axial=ray.z/radial;
    bool leaving=pc.drive<0.;
    int kind=int(-pc.drive*.5);
    float remaining=-pc.drive-2.*float(kind);
    bool charging=!leaving && pc.drive<=1.;
    float power=charging?smoothstep(0.,1.,pc.drive):smoothstep(1.,1.22,pc.drive);
    if(leaving) power=smoothstep(.18,1.,remaining);
    float motion=clamp(pc.motion*2.,0.,1.);
    float clock=pc.time*motion;
    if(leaving) {
        float duration=kind==3?.38:kind==4?.54:.86;
        float age=1.-remaining;
        clock-=duration*age*age*.5*motion;
    }
    float weight=power*smoothstep(.024,.26,radial)*(.35+.65*motion);

    // A slower, braided sheath behind the sharper near particles. The two
    // bands share the same world-space direction, even during a head turn.
    float z=axial+clock*2.;
    float a=field(spoke*5.+vec2(.13*z,.045*z));
    float b=field(spoke*14.+vec2(a,.022*z));
    float ridge=abs(a+.23*b-.64);
    vec3 tint=mix(vec3(.27,.115,.84),vec3(.025,.69,.96),a);
    float veil=.035+.22*exp(-9.*ridge)+.27*exp(-60.*ridge);
    if(medium>0.) veil+=medium*.18*field(spoke*72.+vec2(.1*z,b))*b;
    float thrust=power*motion;
    vec3 jets=slipstream(vec2(angle,axial*.51+clock*2.),196.,pixel/radial,thrust);
    if(medium>0.)
        jets+=medium*.74*slipstream(vec2(angle,axial*.33+clock*.79),337.,pixel/radial,thrust);
    vec3 shine=tint*veil*(.5+.65*power)+jets;
    // Negative drive bands encode the exit type and its normalized lifetime.
    // A spherical wave crosses the forward window, then the sides and stern.
    // The short combat jump leaves only a faint edge so the target stays clear.
    if(leaving) {
        float age=1.-remaining;
        bool broken=kind==4;
        bool gate=kind==2;
        float strength=kind==3?.46:1.;
        vec3 frost=gate?vec3(1.,.54,.13):broken?vec3(1.,.21,.08):vec3(.18,.69,1.);
        float progress=mix(.42,age,motion);
        float r=length(vec2(radial,1.-ray.z)); // chord length on unit sphere
        float breakup=broken?.135*(field(spoke*23.)-.5):.015*(b-.5);
        float d=r-(.045+2.06*progress*progress+.91*progress)+breakup;
        float band=exp(-abs(d)*88.)+.38*exp(-abs(d)*14.);
        float echo=exp(-abs(d+.074)*157.);
        float peak=smoothstep(0.,.1,age)*(1.-smoothstep(.22,.95,age));
        float after=exp(-abs(ray.y)*55.-r*2.7);
        vec3 arc=(frost*band+vec3(.72,.88,1.)*(.44*echo+after))*(.56+.44*b);
        if(gate) arc+=frost*echo*smoothstep(.05,.3,fract(angle*48.));
        if(broken) arc*=.18+1.3*field(spoke*38.);
        vec3 traces=gate?shine.bgr:broken?shine.brr:shine;
        return sky*(1.-.56*weight*strength)+strength*(weight*traces+
               peak*arc*(.12+.88*motion)*(.65+.35*pc.glow));
    }
    // During charge a violet caustic contracts towards the flight axis.
    // Match the travel colours at ignition, without a full-screen flash.
    if(charging) {
        float rim=(radial-.12-.77*(1.-power)-.035*(b-.5));
        float arc=exp(-abs(rim)*72.)+.35*exp(-abs(rim)*13.);
        shine=mix(shine,shine.bgr,.36*(1.-power));
        shine+=motion*(1.-power)*arc*vec3(.56,.48,1.)*(.3+b);
    }
    return sky*(1.-.56*weight)+weight*shine;
}

void main() {
    vec3 ray;
    float pixel;
    vec3 sky=background(ray,pixel);
    if(pc.scene>.5 && pc.drive!=0.) sky=hyperspace(sky,ray,pixel);
    outColor=vec4(sky,1.);
}
