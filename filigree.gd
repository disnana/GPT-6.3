extends RefCounted

# Bake the separate profiles of a rigid part into a small set of indexed surfaces.
const GOLD = Color("e9ad57")
const LIGHT = Color("ffe4a0")
const BRASS = Color("966034")
const STEEL = Color("394661")
const IVORY = Color("ffffde")
const INK = Color("131422")

var _groups := {}
var frame := Transform3D.IDENTITY

func _surface(channel: int) -> SurfaceTool:
	if not _groups.has(channel):
		var s := SurfaceTool.new()
		s.begin(Mesh.PRIMITIVE_TRIANGLES)
		_groups[channel] = s
	return _groups[channel]

func _tri(s: SurfaceTool, a: Vector3, b: Vector3, c: Vector3) -> void:
	var n := (c-a).cross(b-a)
	if n.length_squared() < 1e-17:
		return
	s.set_normal(n.normalized())
	s.add_vertex(a)
	s.add_vertex(b)
	s.add_vertex(c)

# Section data: height along axis, radii on local X and Z, local X offset.
func shape(origin: Vector3, sections: Array, tint: Color, channel := 0, sides := 8, rot := Basis.IDENTITY) -> void:
	var s := _surface(channel)
	s.set_color(tint)
	var xf := frame * Transform3D(rot,origin)
	var prev := PackedVector3Array()
	for j in sections.size():
		var v: Vector4 = sections[j]
		var row := PackedVector3Array()
		for i in sides:
			var a := TAU*i/sides
			row.append(xf * Vector3(v.w+cos(a)*v.y,v.x,sin(a)*v.z))
		for i in sides:
			var k := (i+1)%sides
			if j:
				_tri(s,prev[i],prev[k],row[k])
				_tri(s,prev[i],row[k],row[i])
			if j == 0:
				_tri(s,row[0],row[k],row[i])
			if j == sections.size()-1:
				_tri(s,row[0],row[i],row[k])
		prev = row

func axis(delta: Vector3) -> Basis:
	var y := delta.normalized()
	var x := y.cross(Vector3.BACK if abs(y.z)<0.96 else Vector3.UP).normalized()
	return Basis(x,y,x.cross(y))

func rod(a: Vector3,b: Vector3,r: float,tint: Color,channel := 0, sides := 8) -> void:
	shape(a,[Vector4(0,r,r,0),Vector4(a.distance_to(b),r,r,0)],tint,channel,sides,axis(b-a))

func gem(p: Vector3, size: Vector3, tint: Color, channel := 0, sides := 8) -> void:
	var profile := []
	for j in 7:
		var t := PI*j/6
		profile.append(Vector4(-size.y*cos(t),size.x*sin(t),size.z*sin(t),0))
	shape(p,profile,tint,channel,sides)

func ring(p: Vector3, radius: float, width: float, tint: Color, channel := 0, rot := Basis.IDENTITY, count := 36) -> void:
	var s := _surface(channel)
	s.set_color(tint)
	var xf := frame * Transform3D(rot,p)
	for j in count:
		var a := Vector3.RIGHT.rotated(Vector3.BACK,TAU*j/count)
		var b := Vector3.RIGHT.rotated(Vector3.BACK,TAU*(j+1)/count)
		for i in 6:
			var u := TAU*i/6
			var v := TAU*(i+1)/6
			var c := xf * (a*(radius+width*cos(u))+Vector3.BACK*width*sin(u))
			var d := xf * (b*(radius+width*cos(u))+Vector3.BACK*width*sin(u))
			var e := xf * (b*(radius+width*cos(v))+Vector3.BACK*width*sin(v))
			var f := xf * (a*(radius+width*cos(v))+Vector3.BACK*width*sin(v))
			_tri(s,c,e,d)
			_tri(s,c,f,e)

func bake() -> ArrayMesh:
	var result := ArrayMesh.new()
	for ch in _groups:
		var s: SurfaceTool = _groups[ch]
		s.index()
		s.commit(result)
		var mat := StandardMaterial3D.new()
		mat.vertex_color_use_as_albedo = true
		mat.vertex_color_is_srgb = true
		mat.metallic = 0.65 if ch == 0 else 0.06
		mat.roughness = 0.29 if ch == 0 else 0.68
		if ch == 2:
			mat.emission_enabled = true
			mat.emission = Color.WHITE
			mat.emission_operator = BaseMaterial3D.EMISSION_OP_MULTIPLY
			mat.emission_energy_multiplier = 4.0
		result.surface_set_material(result.get_surface_count()-1,mat)
	_groups.clear()
	return result

static func mount(node: Node3D, mesh: ArrayMesh, lit: Material = null, shadows := true) -> MeshInstance3D:
	var part := MeshInstance3D.new()
	part.mesh = mesh
	for i in mesh.get_surface_count():
		if lit and mesh.surface_get_material(i).emission_enabled:
			part.set_surface_override_material(i,lit)
	if not shadows:
		part.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	node.add_child(part)
	return part
