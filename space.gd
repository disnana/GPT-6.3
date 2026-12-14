extends Node3D
## Deep sky panorama. All scales inside the material are angular, independent
## of camera position and the near/far clipping distances of the combat scene.
var sector: int = 0

const SUN := [Vector3(.54,.31,-.79),Vector3(-.69,.27,-.74),Vector3(-.48,.24,-.84)]
const CENTER := [Vector3(-.42,-.68,-.68),Vector3(.63,.14,-.76),Vector3(-.44,.21,-.87)]
const SIZE := [.727,.452,.314]
const HUE := [Color("ffdaba"),Color("ffd398"),Color("eac3ff")]
const BOUNCE := [Color("839fc3"),Color("c09879"),Color("aa8cdb")]
static var atlas: ImageTexture


func _ready() -> void:
	var n := clampi(sector,0,2)
	if not atlas:
		var compact := RenderingServer.get_current_rendering_method()=="mobile"
		var resolution := 512 if compact else 768
		var noise := FastNoiseLite.new()
		noise.seed = 814
		noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
		noise.frequency = .015*768./resolution
		noise.fractal_octaves = 5 if compact else 7
		noise.fractal_gain = .575
		var image := noise.get_seamless_image(resolution,resolution,false,false,.2)
		image.generate_mipmaps()
		atlas = ImageTexture.create_from_image(image)
	var shader := Shader.new()
	shader.code = SPACE_SKY
	var mat := ShaderMaterial.new()
	mat.shader = shader
	mat.set_shader_parameter("cloud_tex",atlas)
	mat.set_shader_parameter("region",n)
	mat.set_shader_parameter("sol",SUN[n].normalized())
	mat.set_shader_parameter("planet",CENTER[n].normalized())
	mat.set_shader_parameter("radius",SIZE[n])
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	env.sky = Sky.new()
	env.sky.sky_material = mat
	env.sky.radiance_size = Sky.RADIANCE_SIZE_128
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = BOUNCE[n]
	env.ambient_light_energy = .46
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.glow_enabled = true
	env.glow_intensity = .84
	env.glow_strength = 1.07
	env.glow_hdr_threshold = .96
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)
	var sun := DirectionalLight3D.new()
	sun.light_color = HUE[n]
	sun.light_energy = 2.37
	add_child(sun)
	sun.look_at(-SUN[n])
	var reflected := DirectionalLight3D.new()
	reflected.light_color = BOUNCE[n]
	reflected.light_energy = .82
	add_child(reflected)
	reflected.look_at(SUN[n]+Vector3.UP*.45)


const SPACE_SKY := """
shader_type sky;
uniform sampler2D cloud_tex : repeat_enable,filter_linear_mipmap;
uniform int region;
uniform vec3 planet;
uniform vec3 sol;
uniform float radius;

float field(vec2 p) {
	return texture(cloud_tex,p).r;
}
vec3 hash(vec2 p){
	vec3 q=fract(p.xyx*vec3(.1031,.1030,.0973));
	q+=dot(q,q.yxz+33.33);
	return fract((q.xxy+q.yzz)*q.zyx);
}

// Three depth layers, including rare diffraction spikes around bright stars.
vec3 stars(vec2 p,float threshold,float size) {
	vec3 seed=hash(floor(p));
	vec2 q=(fract(p)-.25-seed.xy*.5)/size;
	float r2=dot(q,q);
	float intensity=smoothstep(threshold,1.,seed.z);
	vec3 tint=mix(vec3(.39,.67,1.),vec3(1.,.78,.56),seed.x);
	float core=exp(-r2*3.);
	float glint=exp(-abs(q.x*q.y)*11.-r2*.28)*.4;
	return tint*intensity*intensity*(core+glint*intensity);
}

vec3 deep_space(vec3 d) {
	vec3 axis=normalize(region==1 ? vec3(.71,.69,-.14) : vec3(-.32,1.,.17));
	float gal=dot(axis,d);
	vec2 q=vec2(dot(d,normalize(cross(axis,vec3(0.,0.,1.)))),gal);
	q+=vec2(.48*d.z,float(region)*.37);
	float f=field(q*.22);
	float warp=gal+(f-.5)*.66;
	float gas=field(q*.61+vec2(.04*f,.1*f));
	float detail=field(q*3.87);
	float band=exp(-abs(warp)*4.8);
	float dust=smoothstep(.31,.71,gas*.7+detail*.3);
	float plume=smoothstep(.35,.79,.46*f+.54*gas);
	vec3 a=vec3(.025,.12,.29);
	vec3 b=vec3(.33,.14,.17);
	if (region==1) { a=vec3(.24,.055,.021); b=vec3(.12,.18,.25); }
	if (region==2) { a=vec3(.17,.043,.36); b=vec3(.074,.36,.54); }
	vec3 haze=mix(a,b,smoothstep(.31,.7,field(q*.28+vec2(.33,.43))));
	vec3 color=vec3(.0012,.002,.005)+haze*(.021+band*plume*.74)*(.13+dust);
	color+=haze*.26*exp(-abs(warp)*23.)*dust*detail;
	// Two offset charts avoid pole stretching and conspicuous seams.
	vec2 uv=vec2(atan(d.x,-d.z+1.e-7),asin(clamp(d.y,-1.,1.)));
	if(abs(d.y)>.86) uv=d.xz+17.;
#if CURRENT_RENDERER == RENDERER_MOBILE
	// The finest stars flicker when 3D resolution is reduced on phones.
	color+=stars(uv*43.,.78,.11)*(1.52+.37*band);
#else
	color+=stars(uv*113.,.89,.18)*(.34+band);
	color+=stars(uv*43.,.84,.091)*1.65;
#endif
	color+=stars(uv*13.,.85,.045)*4.8;
	return color;
}

vec3 earth(vec3 n,vec3 d,float daylight,float rim) {
	vec2 uv=vec2(atan(n.x,n.z+.000001)/6.2831853,n.y*.45);
	float plate=field(uv+vec2(.41,.05));
	float grain=field(uv*9.);
	float continent=smoothstep(.518,.54,plate+grain*.038);
	float shelf=smoothstep(.452,.52,plate);
	vec3 ocean=mix(vec3(.004,.032,.101),vec3(.012,.218,.27),shelf*shelf);
	vec3 land=mix(vec3(.032,.063,.023),vec3(.33,.21,.091),smoothstep(.29,.73,grain));
	vec3 ground=mix(ocean,land,continent);
	float ice=smoothstep(.8,.94,abs(n.y)+.12*grain);
	ground=mix(ground,vec3(.76,.88,.95),ice);
	float cloud=field(uv*3.+field(uv)*.097);
	float wisp=field(uv*16.);
	float overcast=smoothstep(.408,.684,.73*cloud+.27*wisp);
	ground*=.61+.39*grain;
	float shine=pow(max(0.,dot(reflect(d,n),sol)),97.);
	ground+=vec3(2.5,2.,1.7)*shine*(1.-continent);
	ground=mix(ground,vec3(.97,.99,1.)*(.36+cloud),overcast);
	float city=smoothstep(.704,.795,field(uv*42.))*continent*shelf*(1.-overcast);
	vec3 nights=vec3(1.,.4,.085)*city*.72*(1.-daylight);
	vec3 rayleigh=vec3(.037,.25,.65)*(.25+rim*1.32);
	return (ground*1.31+rayleigh)*daylight+nights+vec3(.011,.061,.131)*rim;
}

vec3 gas_giant(vec3 n,float daylight) {
	float lat=dot(n,normalize(vec3(-.41,1.,.26)));
	vec2 q=vec2(atan(n.x,n.z+.00001)/6.2831853,lat);
	float whorl=field(q*vec2(4.,1.3));
	float band=lat+.018*(whorl-.5)+.007*field(q*7.);
	float storm=field(vec2(q.x*.34,band*1.43));
	float belts=sin(44.*band+whorl*1.2)*.121+sin(136.*band)*.042;
	vec3 amber=mix(vec3(.27,.048,.012),vec3(.97,.42,.133),smoothstep(.19,.69,storm+belts));
	amber=mix(amber,vec3(1.,.86,.56),smoothstep(.52,.85,storm+belts));
	// The body eclipses the rings, and the rings cast bands back onto it.
	vec3 axis=normalize(vec3(-.41,1.,.26));
	float t=-lat/dot(axis,sol);
	if(t>0.) {
		float r=length(n+t*sol);
		float umbra=smoothstep(1.14,1.54,r)*(1.-smoothstep(2.3,2.47,r));
		daylight*=1.-.64*umbra*smoothstep(.01,.052,abs(r-1.94));
	}
	return amber*(.035+daylight*1.67)*(.63+.65*whorl);
}

vec3 rings(vec3 d,vec3 bg,float t) {
	vec3 normal=normalize(vec3(-.41,1.,.26));
	float denom=dot(d,normal);
	if(abs(denom)<.0001) return bg;
	float travel=dot(planet,normal)/denom;
	if(travel<0. || travel>t) return bg;
	vec3 p=travel*d-planet;
	float r=length(p)/radius;
	if(r<1.14 || r>2.47) return bg;
	float scatter=field(vec2(.18,r*.46));
	float gaps=smoothstep(.004,.013,abs(r-1.94))*smoothstep(.009,.07,abs(r-2.32));
	float optical=clamp(.32+scatter*.69+.12*sin(178.*r)+.065*sin(485.*r),0.,1.);
	float opacity=gaps*optical*smoothstep(1.14,1.54,r)*(1.-smoothstep(2.34,2.47,r));
	float occlusion=length(p-sol*min(0.,dot(sol,p)));
	float light=smoothstep(.43,.48,occlusion);
	vec3 dust=mix(vec3(.44,.24,.14),vec3(1.,.87,.61),scatter);
	return mix(bg,dust*optical*(.07+light*.78),opacity);
}

vec3 background_light(vec3 d) {
	float delta=length(d-sol);
	vec3 sun=region==2 ? vec3(.64,.33,1.) : vec3(1.,.69,.41);
	vec3 bg=deep_space(d);
	if(region==2) {
		vec3 tangent=normalize(cross(sol,vec3(0.,1.,0.)));
		float arc=atan(dot(cross(tangent,sol),d),dot(tangent,d)+1.e-7);
		float rays=field(vec2(2.*arc/6.2831853,delta*.065));
		bg+=sun*exp((.313-delta)*17.)*(.022+pow(rays,3.)*2.6)*smoothstep(.1,.22,delta);
		bg+=sun*exp(-abs(delta-.316)*95.)*2.61;
	} else {
		bg+=sun*(14.*(1.-smoothstep(.024,.026,delta)) + 2.3*exp(-delta*23.)+.13*exp(-delta*3.4));
		bg+=sun*exp(-abs(dot(d,normalize(vec3(0.,-sol.z,sol.y))))*610.-delta*7.);
	}
	if(region==0) {
		vec3 moon=normalize(vec3(-.64,.27,-1.));
		float chord=length(cross(d,moon))/.064;
		if(chord<1. && dot(moon,d)>0.) {
			vec3 m=normalize((d*dot(moon,d)-moon)/.064 - d*sqrt(1.-chord*chord));
			float stone=.25+field(m.xy*.11)*.6+field(m.xy*.7)*.15;
			bg=vec3(.81,.74,.7)*stone*max(0.,dot(m,sol))+vec3(.014,.025,.047)*max(0.,dot(m,planet));
		}
	}
	return bg;
}

void sky() {
	vec3 d=EYEDIR;
	float along=dot(d,planet);
	float dist=length(cross(d,planet));
	float edge=dist-radius;
	float t=12.;
	// The disc is opaque. Skip the nebula, stars and solar corona behind it.
	vec3 bg=vec3(0.);
	if(along<=0. || edge>=0.) bg=background_light(d);
	if(along>0.) {
		float bright=smoothstep(-.48,.44,dot(normalize(d*along-planet),sol));
		vec3 atm=vec3(.045,.43,1.);
		if(region==1) atm=vec3(1.,.33,.047);
		if(region==2) atm=vec3(.57,.16,1.);
		if(edge<0.) {
			t=along-sqrt(max(radius*radius-dist*dist,0.));
			vec3 n=(t*d-planet)/radius;
			float day=smoothstep(-.17,.86,dot(n,sol));
			float rim=pow(max(0.,1.+dot(n,d)),3.);
			if(region==0) bg=earth(n,d,day,rim);
			if(region==1) bg=gas_giant(n,day);
			if(region==2) {
				float rock=field(n.xy*.29+field(n.xy*.7)*.027);
				bg=vec3(.029,.018,.055)*rock*rock;
				bright=1.;
			}
			bg+=atm*rim*rim*(.26+bright*1.48);
		} else {
			bg+=atm*(.072+bright*.91)*(exp(-edge*124.)+exp(-edge*25.)*.161);
		}
	}
	if(region==1) bg=rings(d,bg,t);
	COLOR=bg;
}
"""
