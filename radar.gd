extends RefCounted
## Heading-up scope in the ship's local frame. A contact's foot marks its
## location on the flight plane. The stem rises or falls with relative height.
const RANGES = [600.,1200.,300.,0.]
const ALLY_LIMIT := 120
const BLUE := Color("84baff")
const PINK := Color("ff78c4")
const GRID := Color("87c6e54a")
const GLASS := Color("051325dc")
var index := 0
var _reach := 600.
var _radius := 82.
var _center := Vector2.ZERO
var _local := Transform3D.IDENTITY
var _sums := PackedVector3Array()
var _counts := PackedInt32Array()

func _init():
	_sums.resize(36)
	_counts.resize(36)

func cycle(g):
	index = (index+1)%RANGES.size()
	g.score_audio.play("lock")
	g.note("RADAR    /    %d m"%RANGES[index] if RANGES[index]>0 else "RADAR    /    OFF")

func _project(v:Vector3)->Vector2:
	# Reserve the outside track for contacts beyond the scan range.
	var plane := Vector2(v.x,v.z)
	var bearing := plane.normalized()
	if plane.length_squared()<.0001:
		bearing = Vector2.UP if v.y>=0 else Vector2.DOWN
	var d := v.length()
	if d>_reach: return _center+bearing*(_radius-2.)
	var foot := _center+plane*((_radius-11.)/_reach)
	# Near-vertical contacts need separation from the player's silhouette.
	if foot.distance_squared_to(_center)<144.:
		return _center+bearing*12.
	return foot

func _elevate(h,v:Vector3,tint:Color)->Vector2:
	var base := _project(v)
	if v.length_squared()>_reach*_reach or absf(v.y)<_reach*.035: return base
	var tip := base-Vector2.DOWN*signf(v.y)*clampf(absf(v.y)*_radius/_reach,4.,16.)
	tip = _center+(tip-_center).limit_length(_radius-5.)
	h.draw_line(base,tip,Color(tint,.76),1.3,true)
	h.draw_line(base-Vector2.RIGHT*2.,base+Vector2.RIGHT*2.,tint,1.)
	return tip

func _grid(h):
	var c := _center
	var r := _radius
	h.draw_circle(c,r+6,GLASS)
	h.draw_arc(c,r,0,TAU,80,Color(h.AQUA,.68),1.5,true)
	h.draw_arc(c,(r-11.)*.5,0,TAU,48,GRID,1.,true)
	var spread := deg_to_rad(42.)
	var left := Vector2.UP.rotated(-spread)
	var right := Vector2.UP.rotated(spread)
	h.draw_colored_polygon(PackedVector2Array([c,c+left*r,c+Vector2.UP*(r-1.),c+right*r]),Color(h.AQUA,.055))
	h.trace([c+left*r,c,c+right*r],GRID,1.)
	for i in 4:
		var arm := Vector2.UP.rotated(i*PI*.5)
		h.draw_line(c+arm*10,c+arm*r,GRID,1.)
		h.draw_line(c+arm*(r-6),c+arm*(r+3),h.AQUA,2.)
		for j in range(1,6):
			var d := arm.rotated(j*TAU/24.)
			h.draw_line(c+d*(r-3.),c+d*r,GRID,1.)
	var size := 16 if h.g.mobile else 14
	h.label("%dm"%_reach,c+Vector2(0,-r+19),size,h.STEEL,.5)

func _wings(h,ships:Array):
	# Sample the entire roster at even intervals. In large fleets merge blips
	# by bearing and range band so they don't hide enemies near the player.
	var n := mini(ships.size(),ALLY_LIMIT)
	_sums.fill(Vector3.ZERO)
	_counts.fill(0)
	for i in n:
		var ship:Node3D = ships[floori(i*float(ships.size())/n)]
		if not is_instance_valid(ship): continue
		var v:Vector3 = _local*ship.position
		var d := v.length_squared()
		if d>_reach*_reach: continue
		if n<=12:
			h.draw_circle(_project(v),2.4,h.AQUA)
			continue
		var bin := posmod(roundi(atan2(v.z,v.x)*12./TAU),12)
		if d>_reach*_reach*.36: bin+=24
		elif d>_reach*_reach*.0625: bin+=12
		_sums[bin]+=v
		_counts[bin]+=1
	if n<=12: return
	for i in _counts.size():
		if not _counts[i]: continue
		var pos := _project(_sums[i]/_counts[i])
		h.draw_circle(pos,minf(4.,1.6+sqrt(_counts[i])*.52),Color(h.AQUA,.83))

func _ports(h):
	var orbital = h.g.orbital
	if not orbital.visible: return
	var haven := _elevate(h,_local*orbital.station.position,h.AQUA)
	h.draw_rect(Rect2(haven-Vector2(5,5),Vector2(10,10)),GLASS)
	h.draw_rect(Rect2(haven-Vector2(5,5),Vector2(10,10)),h.AQUA,false,1.5)
	h.draw_line(haven-Vector2.RIGHT*3,haven+Vector2.RIGHT*3,h.AQUA,1.5)
	h.draw_line(haven-Vector2.DOWN*3,haven+Vector2.DOWN*3,h.AQUA,1.5)
	if orbital.flagship.visible:
		var pos := _elevate(h,_local*orbital.flagship.position,BLUE)
		h.trace([pos+Vector2(-6,-3),pos+Vector2(0,3),pos+Vector2(6,-3)],BLUE,3.)

func _hostile(h,f:Dictionary,chosen:bool):
	var v:Vector3 = _local*f.node.position
	var raid:bool = f==h.g.encounter.raider
	var tint:Color = PINK if raid else h.RED
	var pos := _elevate(h,v,tint)
	if v.length_squared()>_reach*_reach:
		var outer := (pos-_center).normalized()
		var inner := pos-outer*6
		h.trace([inner+outer.orthogonal()*4,pos,inner-outer.orthogonal()*4],tint,2.)
	else:
		h.draw_circle(pos,4. if f.heavy else 2.8,tint)
	if raid:
		h.draw_arc(pos,6.,0,TAU,16,PINK,1.6,true)
	if chosen:
		for side in [-1.,1.]:
			var edge:Vector2 = pos+Vector2.RIGHT*side*8
			var tip:Vector2 = Vector2.LEFT*side*3
			h.trace([edge+tip+Vector2.UP*5,edge+Vector2.UP*5,edge+Vector2.DOWN*5,edge+tip+Vector2.DOWN*5],h.ICE,1.6)
		var readout := "%dm    /    Y %+dm"%[roundi(v.length()),roundi(v.y)]
		var below := _center+Vector2.DOWN*(_radius+6.)
		h.draw_rect(Rect2(below-Vector2(93,0),Vector2(186,23)),GLASS)
		h.label(readout,below+Vector2.DOWN*17,15 if h.g.mobile else 14,h.ICE,.5)

func draw(h,center:Vector2,radius:float):
	_reach = RANGES[index]
	if _reach<=0.: return
	var g = h.g
	_center = center
	_radius = radius
	_local = g.p.transform.inverse()
	_grid(h)
	_wings(h,g.friends)
	_ports(h)
	for f in g.foes:
		if f!=g.target and f!=g.encounter.raider and is_instance_valid(f.node): _hostile(h,f,false)
	var goal:Vector3 = g.objective()
	if goal.is_finite():
		var pos := _elevate(h,_local*goal,h.AMBER)
		var d := 8. if g.hunt else 6.
		h.trace([pos+Vector2.UP*d,pos+Vector2.RIGHT*d,pos+Vector2.DOWN*d,pos+Vector2.LEFT*d,pos+Vector2.UP*d],h.AMBER,2.)
	var raider:Dictionary = g.encounter.raider
	if not raider.is_empty() and raider!=g.target and is_instance_valid(raider.node): _hostile(h,raider,false)
	if not g.target.is_empty() and is_instance_valid(g.target.node): _hostile(h,g.target,true)
	h.trace([center+Vector2(-5,5),center+Vector2.UP*6,center+Vector2(5,5),center+Vector2.DOWN*3,center+Vector2(-5,5)],h.ICE,2.)
