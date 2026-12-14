extends RefCounted
var windup := 0.
var cooldown := 0.
var window := 0.
var origin := Transform3D.IDENTITY
var destination := Vector3.ZERO
var speed := Vector3.ZERO
var ring:Node3D

func close_ring():
	if is_instance_valid(ring): ring.queue_free()
	ring = null

func reset():
	close_ring()
	cooldown = 0.
	windup = 0.
	window = 0.

func clear_exit(g,pos:Vector3)->bool:
	if pos.length()>1360: return false
	for r in g.belt.rocks:
		if pos.distance_to(Vector3(r.x,r.y,r.z))<r.w+10: return false
	if g.capital and g.capital.visible:
		var d:Vector3 = pos-g.capital.position
		if absf(d.z)<130 and Vector2(d.x,d.y).length()<60: return false
	return true

func press(g):
	if windup>0: return
	if not g.hunt and not g.endless and g.sector==2 and g.step in [1,2]:
		g.note("CORE INTERFERENCE")
		return
	if window>0:
		if clear_exit(g,origin.origin):
			close_ring()
			transfer(g,origin,speed)
			window = 0
			g.note("SQUADRON RECALLED")
		else: g.note("RETURN POINT BLOCKED")
		return
	if cooldown>0: return
	destination = g.p.position-g.p.basis.z*240
	if not clear_exit(g,destination):
		g.note("EXIT OBSTRUCTED")
		return
	windup = .68
	g.score_audio.play("spool")
	ring = Node3D.new()
	g.fleet.add_child(ring)
	ring.position = destination
	ring.basis = g.p.basis
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = Color(.14,2.3,3.4)
	for i in 3:
		var hoop := MeshInstance3D.new()
		var mesh := TorusMesh.new()
		mesh.outer_radius = 20.+i*3.
		mesh.inner_radius = mesh.outer_radius-.74
		mesh.rings = 48
		mesh.ring_segments = 8
		hoop.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		mesh.material = mat
		hoop.mesh = mesh
		hoop.rotation.x = PI*.5
		hoop.position.z = i*3.
		ring.add_child(hoop)

func tick(g,dt:float):
	cooldown = maxf(0,cooldown-dt)
	if window>0:
		window = maxf(0,window-dt)
		if window<=0: close_ring()
		else: ring.scale = Vector3.ONE*smoothstep(0.,.55,window)
	if windup<=0: return
	windup = maxf(0,windup-dt)
	ring.scale = Vector3.ONE*maxf(.1,1.-windup)
	if windup<=0:
		if not clear_exit(g,destination) or (not g.hunt and not g.endless and g.sector==2 and g.step in [1,2]):
			close_ring()
			g.note("JUMP CANCELLED")
			return
		origin = g.p.transform
		speed = g.p.v
		# Reuse the portal as a visible, shrinking return anchor.
		ring.transform = origin
		ring.get_child(0).mesh.material.albedo_color = Color(3.,1.5,.18)
		transfer(g,Transform3D(g.p.basis,destination),speed)
		cooldown = 10.
		window = 3.
		g.jumps += 1
		g.note("G   /   RETURN TO ANCHOR")

func transfer(g,pose:Transform3D,v:Vector3):
	g.reactor.reveal()
	g.fx.blast(g.p.position,20,3)
	g.fx.beam(g.p.position,pose.origin,3)
	g.p.transform = pose
	g.p.v = v
	g.p.warp_view()
	g.salvo.prune_locks()
	g.hurt = maxf(.24,g.hurt)
	g.score_audio.play("warp")
	g.phenomena.ascension(pose.origin)
	for i in g.friends.size():
		var ally:Node3D = g.friends[i]
		var ai = g.squadron.pilots[i]
		ally.transform = pose*Transform3D(Basis.IDENTITY,ai.home)
		if i<8: g.fx.blast(ally.position,4,0)
		if i>=g.squadron.DETAIL: g.squadron.batches[ai.batch].set_instance_transform(ai.slot,ally.transform)
