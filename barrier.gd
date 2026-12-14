extends RefCounted
## Heavy ships reserve the outer part of their total durability for a
## rechargeable field. Disabling it leaves a brief opening at close range.
const BREAK_TIME := 3.6
const REACH := 125.
const CHARGE_RATE := 8.
const FX := """
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, shadows_disabled;
uniform float age;
uniform float shattered;
void vertex() {
	VERTEX *= 1.0 + age*(.06 + shattered*.42);
}
void fragment() {
	float rim = pow(1.-max(0.,dot(NORMAL,VIEW)),2.);
	float bands = smoothstep(.75,1.,sin(UV.y*84.-age*16.));
	ALBEDO = mix(vec3(.04,1.3,2.4),vec3(2.3,.59,.13),shattered);
	ALPHA = (.11 + rim + .18*bands)*(1.-age)*smoothstep(2.,15.,-VERTEX.z);
}
"""
var shell := SphereMesh.new()
var shader := Shader.new()

func _init():
	shell.radius = 1.
	shell.height = 2.
	shell.radial_segments = 28
	shell.rings = 12
	shader.code = FX

func equip(f:Dictionary):
	if f.type!=1 and not (f.type==-1 and f.heavy): return
	f.capacity = 34.
	f.field = f.capacity
	f.regen = 0.
	f.opening = 0.

func step(f:Dictionary,dt:float):
	if not f.has("field"): return
	f.opening = maxf(0.,f.opening-dt)
	f.regen = maxf(0.,f.regen-dt)
	if f.regen>0 or f.slow>0 or f.field>=f.capacity: return
	var restored := minf(CHARGE_RATE*dt,f.capacity-f.field)
	f.hp += restored
	f.field += restored

func impact(g,f:Dictionary,damage:float,channel:int):
	if not f.has("field"):
		f.hp -= damage
		return
	f.regen = 5.
	if f.field>0:
		# One unit of pulse energy removes two units of field. Only the
		# unused part crosses to the hull at its original strength.
		var gain := 2. if channel==0 else 1.
		var spent := minf(f.field,damage*gain)
		f.field -= spent
		f.hp -= spent
		damage = maxf(0.,damage-spent/gain)
		if f.field<=0:
			f.opening = BREAK_TIME
			f.think = 0.
			if f==g.target: g.note("SHIELD DOWN    /    CLOSE TO 125 m")
		if channel>=0 or f.field<=0: flash(f)
	elif channel in [0,1] and f.opening>0 and g.p.position.distance_squared_to(f.node.position)<=REACH*REACH:
		damage *= 1.65
		if f==g.target and channel==1: g.note("BREACH    /    x1.65")
	f.hp -= damage

func flash(f:Dictionary):
	var bubble := MeshInstance3D.new()
	bubble.mesh = shell
	bubble.scale = Vector3.ONE*(15. if f.heavy else 11.)
	bubble.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var mat := ShaderMaterial.new()
	mat.shader = shader
	mat.set_shader_parameter("age",0.)
	mat.set_shader_parameter("shattered",1. if f.field<=0 else 0.)
	bubble.material_override = mat
	f.node.add_child(bubble)
	var t := bubble.create_tween()
	t.tween_property(mat,"shader_parameter/age",1.,.34 if f.field<=0 else .17)
	t.tween_callback(bubble.queue_free)

func draw(h,f:Dictionary,pos:Vector2,distance:float):
	if not f.has("field"):
		h.meter(pos+Vector2(-24,-31),48,4,float(f.hp)/f.max,h.RED)
		return
	h.meter(pos+Vector2(-32,-31),64,4,(f.hp-f.field)/(f.max-f.capacity),h.RED)
	h.meter(pos+Vector2(-32,-38),64,4,f.field/f.capacity,h.AQUA)
	if f.opening>0:
		h.label("BREACH x1.65" if distance<=REACH else "125 m   %.1fs"%f.opening,pos+Vector2.UP*46,15,h.AMBER,.5)
