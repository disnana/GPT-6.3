extends Node3D

# Only the inner ring participates in flight and targeting.
const DOCKS := preload("res://orbital.gd").DOCKS
var rocks: Array = []
var sector: int = 0
var _rng := RandomNumberGenerator.new()
var _noise := FastNoiseLite.new()
var _stone := ShaderMaterial.new()

const SURFACE = """
shader_type spatial;
varying vec3 local;
varying vec4 tint;
float grain(vec3 p) {
	vec3 f = fract(p);
	f = f*f*(3.0-2.0*f);
	vec3 cell = floor(p);
	vec4 a = vec4(dot(cell, vec3(1., 47., 113.))) + vec4(0.,1.,47.,48.);
	vec4 h = mix(fract(sin(a)*4375.31),fract(sin(a+113.0)*4375.31),f.z);
	vec2 b = mix(h.xz,h.yw,f.x);
	return mix(b.x,b.y,f.y);
}
void vertex() {
	local = VERTEX;
	tint = INSTANCE_CUSTOM;
}
void fragment() {
	vec3 p = local * 9.0;
	float ice = tint.w;
	float vein = grain(p*1.4);
	float dust = grain(p*5.3);
	float near_mix = 1.0 - smoothstep(0.16,0.78,length(fwidth(p)));
	float detail = mix(0.5,grain(p*19.0),near_mix);
	float seam = smoothstep(0.47,0.50,vein)*(1.0-smoothstep(0.50,0.54,vein));
	float luminance = 0.46 + 0.59*vein + 0.50*dust + 0.36*(detail-0.5);
	ALBEDO = tint.rgb * COLOR.rgb * luminance + (0.03 + ice*0.16)*seam*COLOR.r;
	ROUGHNESS = clamp(0.99-ice*0.44-dust*0.15,0.28,1.0);
	METALLIC = 0.055 + 0.16*seam;
	// Local height derivatives introduce a fine surface normal without UV seams.
	vec3 a = dFdx(local);
	vec3 b = dFdy(local);
	float h = (dust + 0.18*detail + seam*0.2)*0.005;
	vec3 g = dFdx(VERTEX)*dFdx(h)/max(dot(a,a),0.000001)
	       + dFdy(VERTEX)*dFdy(h)/max(dot(b,b),0.000001);
	NORMAL = normalize(NORMAL - g * (near_mix / max(1.,length(g)*2.8)));
}
"""

func _ready() -> void:
	_rng.seed = 17713 + sector * 931
	_noise.seed = _rng.randi_range(1, 999999)
	_noise.frequency = 1.0
	_noise.fractal_octaves = 4
	var shader := Shader.new()
	shader.code = SURFACE
	_stone.shader = shader
	for i in 4:
		_batch(8, 24, 0)
	for i in 7:
		_batch(60, 8, 1)
	for i in 4:
		_batch(560, 2, 2)

func _direction() -> Vector3:
	var t := _rng.randf_range(-PI, PI)
	var z := _rng.randf_range(-1, 1)
	var r := sqrt(1.0-z*z)
	return Vector3(r*cos(t),z,r*sin(t))

func _inner(radius: float) -> Vector3:
	while true:
		var p := _direction() * _rng.randf_range(240,850)
		p.y *= 0.39
		if p.length() < 240 or (absf(p.x)<100+radius and absf(p.y)<100+radius):
			continue
		# Reserve the launch corridor and both solar wings. Mirror instead
		# of rerolling so the rest of the seeded belt stays reproducible.
		var dock:Vector3 = DOCKS[sector]
		var nearest := Geometry3D.get_closest_point_to_segment(p,Vector3.ZERO,dock)
		if p.distance_to(nearest)<radius+36. or p.distance_to(dock)<radius+120.:
			p.z = -p.z
		var valid := true
		for other: Vector4 in rocks:
			if p.distance_to(Vector3(other.x,other.y,other.z)) < radius+other.w+52:
				valid = false
				break
		if valid:
			rocks.append(Vector4(p.x,p.y,p.z,radius))
			return p
	return Vector3.ZERO

func _outer(radius: float) -> Vector3:
	# Inclined ecliptic, narrow core with outlying fragments.
	var t := _rng.randf_range(0.39,TAU-0.39)
	var scatter := _rng.randfn(0,0.115)
	if _rng.randf() < 0.14:
		scatter *= 2.8
	var p := Vector3(sin(t),scatter,-cos(t)).normalized()
	p = p.rotated(Vector3.BACK,0.23+sector*0.13)
	return p*_rng.randf_range(1801+radius*1.5,4799-radius*1.5)

func _batch(count: int, detail: int, tier: int) -> void:
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_custom_data = true
	mm.mesh = _shape(detail)
	mm.instance_count = count
	var base: Color = [Color("91877f"),Color("ac6649"),Color("9689bc")][sector]
	for i in count:
		var radius := _rng.randf_range(10.0,32.0)
		if tier == 1:
			radius = 21 + pow(_rng.randf(),3)*157
		elif tier == 2:
			radius = 2.7 + pow(_rng.randf(),2)*14
		var p := _inner(radius) if tier == 0 else _outer(radius)
		var basis := Basis(_direction(),_rng.randf_range(-PI,PI))
		if tier != 0:
			basis = basis.scaled(Vector3(_rng.randf_range(0.58,1.1),_rng.randf_range(0.49,1.13),1))
		mm.set_instance_transform(i,Transform3D(basis.scaled(Vector3.ONE*radius),p))
		var tone := base.lerp(Color("c6c6c9"),_rng.randf_range(0.0,0.38)).srgb_to_linear()
		tone *= _rng.randf_range(0.59,1.22)
		tone.a = _rng.randf_range(0.47,1.0) if sector == 2 else 0.0
		mm.set_instance_custom_data(i,tone)
	var group := MultiMeshInstance3D.new()
	group.multimesh = mm
	if tier != 0:
		group.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(group)

func _shape(n: int) -> ArrayMesh:
	var craters: Array[Vector4] = []
	for i in (14 if n > 10 else 4):
		var axis := _direction()
		var size := _rng.randf_range(0.125,0.41)
		craters.append(Vector4(axis.x,axis.y,axis.z,size))
	var offset := _direction()*67.0
	var vertices := PackedVector3Array()
	var normals := PackedVector3Array()
	var colors := PackedColorArray()
	var indices := PackedInt32Array()
	# Weld common edges before accumulating normals on the six cube faces.
	var weld := {}
	for face in [Vector3.RIGHT,Vector3.LEFT,Vector3.UP,Vector3.DOWN,Vector3.BACK,Vector3.FORWARD]:
		var u := Vector3(face.y,face.z,face.x)
		var v: Vector3 = face.cross(u)
		var grid := PackedInt32Array()
		for j in n+1:
			for i in n+1:
				var key: Vector3 = n*face + (2*i-n)*u + (2*j-n)*v
				if not weld.has(key):
					var d := key.normalized()
					var rough := _noise.get_noise_3dv(offset+d*2.4)
					var scale_factor := 1.00 + 0.31*_noise.get_noise_3dv(offset+d*1.28) + 0.14*rough
					var shade := 0.68 + 0.36*rough
					for crater in craters:
						var dist := d.distance_to(Vector3(crater.x,crater.y,crater.z))/crater.w
						if dist < 1.22:
							var bowl := 1.0 - smoothstep(0.24,0.91,dist)
							var rim := 1.0 - smoothstep(0.0,0.28,absf(dist-0.92))
							scale_factor += crater.w*(0.13*rim-0.37*bowl)
							shade += 0.22*rim - 0.26*bowl
					weld[key] = vertices.size()
					vertices.append(d*scale_factor)
					normals.append(Vector3.ZERO)
					var tone := clampf(shade,0.14,1.0)
					colors.append(Color(tone,tone,tone))
				grid.append(weld[key])
				if i > 0 and j > 0:
					var k := grid.size()-1
					indices.append_array(PackedInt32Array([grid[k-n-2],grid[k-1],grid[k],grid[k-n-2],grid[k],grid[k-n-1]]))
	for k in range(0,indices.size(),3):
		var a := indices[k]
		var b := indices[k+1]
		var c := indices[k+2]
		var normal := (vertices[c]-vertices[a]).cross(vertices[b]-vertices[a]).normalized()
		normals[a] += normal
		normals[b] += normal
		normals[c] += normal
	for i in normals.size():
		normals[i] = normals[i].normalized()
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = vertices
	arrays[Mesh.ARRAY_NORMAL] = normals
	arrays[Mesh.ARRAY_COLOR] = colors
	arrays[Mesh.ARRAY_INDEX] = indices
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays)
	mesh.surface_set_material(0,_stone)
	return mesh
