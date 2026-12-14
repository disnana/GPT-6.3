extends RefCounted
## Decisions run more slowly than locomotion. Each pilot stores a sampled course.
const RESPONSE = [.52,.34,.23,.145,.09]
const LEAD = [.18,.66,.8,.92,.99]
const REST = [1.45,1.1,1.,.9,.82]
const ROLES = ["HUNTER","FLANK","GUARD","CUTTER"]
var orders := 0
var last_action := ""

func seed_pilot(f:Dictionary,index:int):
	f.role = index%4
	f.side = -1 if (index/2)%2==0 else 1
	f.think = 0.
	f.course = -f.node.basis.z
	f.aim = Vector3.ZERO
	f.intent = "PURSUE"
	f.slow = 0.
	f.break_cd = 0.
	f.tail_side = 0.
	f.shaking = false

func think(g,f:Dictionary,dest:Vector3,vel:Vector3,bomber:bool):
	var rank:int = g.career.level
	var n:Node3D = f.node
	var delta := dest-n.position
	var d := delta.length()
	var dir := delta.normalized()
	var course := dir
	f.think = RESPONSE[rank]
	if f.run<=0: f.shaking = false
	if f.evade<=0: f.tail_side = 0.
	var intent := "PURSUE"
	var right:Vector3 = g.p.basis.x*f.side
	var approach:Vector3 = (delta+vel*minf(1.1,d/180.)*.45).normalized()
	if rank>0: course = approach
	if d<52 and f.run<-.8: f.run = 1.45
	if f.run>0:
		intent = "BREAK"
		course = -n.basis.z+n.basis.x*.16
	elif rank>=2:
		if f.role==1 and d>135:
			intent = "FLANK"
			course = (delta+right*125+Vector3.UP*43).normalized()
		elif f.role==2 and d<175:
			intent = "ORBIT"
			course = dir*.36+right*.88+Vector3.DOWN*.23
		elif f.role==3 and d>105:
			intent = "CUT OFF"
			course = (delta+vel*1.4-right*57).normalized()
		if rank>=3:
			if f.hp<f.max*.34 and f.break_cd<=0:
				f.run = 1.1
				f.break_cd = 5.
				intent = "RETREAT"
				course = -dir+right*.5
			elif not bomber and g.p.boosting:
				intent = "INTERCEPT"
				course = (delta+vel*minf(1.5,d/205.)).normalized()
			elif not bomber and f.role==0 and not g.target.is_empty() and g.target!=f:
				intent = "COVER"
				course = (delta+g.p.basis.z*90).normalized()
		if f.tail_side!=0 and f.evade>0 and f.break_cd<=0 and g.squadron.formation==g.squadron.PINCER:
			# A pincer can also force a bomber off its attack run.
			f.shaking = true
			f.run = .82
			f.break_cd = 3.2
			intent = "SHAKE TAIL"
			course = n.basis.x*f.tail_side-n.basis.z*.25
			f.tail_side = 0.
		elif rank==4 and not bomber and (g.jammed or g.heat>.82):
			intent = "PRESS"
			course = approach
		if intent!="SHAKE TAIL" and (f.evade>0 or (rank>=3 and g.target==f and g.cd>0 and d<220)):
			intent = "DODGE"
			course = course*.34+n.basis.x*f.side+n.basis.y*sin(g.time*5.+f.phase)
	elif rank==1:
		course += n.basis.x*sin(g.time*1.8+f.phase)*(.63 if f.evade>0 else .14)
	if f.get("opening",0.)>1. and rank>=1 and not bomber and d<200.:
		course = -dir+n.basis.x*f.side*.52
		intent = "DISENGAGE"
	if g.encounter.raider==f:
		# A raider must hold the tether instead of firing. After theft it
		# retreats toward the edge of the arena, never beyond pursuit.
		if g.encounter.stolen:
			intent = "THIEF"
			var outward := n.position.normalized()
			course = -dir+right*.4
			if n.position.length()>1050:
				course = (course-outward*2.).normalized()
		else:
			intent = "SIPHON"
			course = approach*clampf((d-160.)/90.,-.6,1.)+right*.54
	# Local separation and rock clearance use only nearby geometry.
	var avoid := Vector3.ZERO
	for other in g.foes:
		if other==f: continue
		var offset:Vector3 = n.position-other.node.position
		if offset.length_squared()<900: avoid += offset.normalized()*(1.-offset.length()/30.)
	for rock in g.belt.rocks:
		var c := Vector3(rock.x,rock.y,rock.z)
		if c.distance_squared_to(n.position)>14400: continue
		var foot := Geometry3D.get_closest_point_to_segment(c,n.position,n.position+course.normalized()*76)
		if c.distance_to(foot)<rock.w+11:
			avoid += (foot-c).normalized()*2
	if avoid.length()>.55: intent = "AVOID"
	f.course = (course+avoid).normalized()
	if f.course.is_zero_approx(): f.course = dir
	f.intent = intent
	last_action = intent
	orders += 1
	var eta := d/325.
	for i in rank:
		eta = (delta+vel*eta).length()/325.
	f.aim = dest+vel*(eta*LEAD[rank])
	if rank<3:
		f.aim += n.basis.x*sin(f.phase+g.time*2.5)*[15.,5.,2.][rank]

func can_fire(g,f:Dictionary)->bool:
	if g.encounter.raider==f: return false
	if f.shaking and f.run>0: return false
	var a:Vector3 = f.node.position
	for rock in g.belt.rocks:
		var c := Vector3(rock.x,rock.y,rock.z)
		if c.distance_to(Geometry3D.get_closest_point_to_segment(c,a,f.aim))<rock.w*.9: return false
	if g.career.level>=3:
		for other in g.foes:
			if f==other: continue
			var c:Vector3 = other.node.position
			if c.distance_to(Geometry3D.get_closest_point_to_segment(c,a,f.aim))<8: return false
	return true
