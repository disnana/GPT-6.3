extends RefCounted
## Landscape touch controls. A finger owns its original action until released,
## so crossing a neighbouring button during a turn never changes systems.

var axes := Vector3.ZERO
var steer := Vector2.ZERO
var roll := 0.
var boost := false
var drift := false
var track := false
var goal := false
var fire := false
var salvo := false
var port := false
var deck := false
var expanded := false

const KEYS = {
	"BURN L": KEY_BRACKETLEFT, "BURN R": KEY_BRACKETRIGHT,
	"HYPER": KEY_H, "FEED": KEY_J, "RADAR": KEY_M, "POWER": KEY_T, "PAUSE": KEY_ESCAPE, "WARP": KEY_G, "ARC": KEY_R, "SKILL": KEY_U,
	"FLIP": KEY_X, "VIEW": KEY_V, "TARGET": KEY_TAB, "ASCEND": KEY_B,
	"ASSIST": KEY_L, "FORM": KEY_Y, "ORDER": KEY_Z, "LINK": KEY_I,
	"PULSE": KEY_1, "LANCE": KEY_2, "NOVA": KEY_3, "STASIS": KEY_4,
	"LINK 1": KEY_1, "LINK 2": KEY_2, "LINK 3": KEY_3, "LINK 4": KEY_4
}
const PANEL = [
	"ROLL L", "ROLL R", "UP", "DOWN", "DRIFT",
	"HAVEN", "AEGIS", "FLIP", "RADAR", "TARGET",
	"FORM", "ORDER", "ASCEND", "LINK", "CLOSE",
	"PULSE", "LANCE", "NOVA", "STASIS", "ASSIST",
	"LINK 1", "LINK 2", "LINK 3", "LINK 4", ""
]
var _fingers := {}
var _buttons := {}
var _bounds := Rect2()
var _scale := 1.
var _pad := Vector2.ZERO
var _panel := Rect2()
var _aim_origin := Vector2.ZERO
var _show_aim := false

func reset():
	_fingers.clear()
	expanded = false
	_sync()

func _layout(rect:Rect2):
	if rect==_bounds: return
	if _bounds.has_area(): reset()
	_bounds = rect
	_scale = minf(1.,minf(rect.size.x/1280.,rect.size.y/640.))
	var left := Vector2(rect.position.x,rect.end.y)
	var right := rect.end
	_pad = left+Vector2(113,-116)*_scale
	_panel = Rect2(Vector2(rect.get_center().x,rect.end.y)+Vector2(-280,-380)*_scale,Vector2(560,370)*_scale)
	_buttons.clear()
	var cell := Vector2(102,79)*_scale
	for i in 3:
		_buttons[["WARP","GOAL","BOOST"][i]] = Rect2(left+Vector2(12+112*i,-294)*_scale,cell)
		_buttons[["ARC","SKILL","SALVO"][i]] = Rect2(right+Vector2(-338+112*i,-294)*_scale,cell)
	_buttons["MORE"] = Rect2(left+Vector2(236,-198)*_scale,cell)
	_buttons["TRACK"] = Rect2(left+Vector2(236,-102)*_scale,cell)
	for i in 2:
		_buttons[["BURN L","BURN R"][i]] = Rect2(left+Vector2(12+i*112,-370)*_scale,Vector2(102,64)*_scale)
	_buttons["POWER"] = Rect2(left+Vector2(236,-370)*_scale,Vector2(102,64)*_scale)
	for i in 3:
		_buttons[["VIEW","HYPER","FEED"][i]] = Rect2(right+Vector2(-338+112*i,-370)*_scale,Vector2(102,64)*_scale)
	_buttons["PAUSE"] = Rect2(Vector2(right.x,rect.position.y)+Vector2(-92,5)*_scale,Vector2(86,76)*_scale)
	_buttons["FIRE"] = Rect2(right+Vector2(-166,-173)*_scale,Vector2(144,144)*_scale)
	for i in PANEL.size():
		if PANEL[i]=="": continue
		_buttons[PANEL[i]] = Rect2(_panel.position+Vector2(10+(i%5)*109,10+floori(i/5.)*71)*_scale,Vector2(103,65)*_scale)

func _action(point:Vector2)->String:
	if expanded and _panel.has_point(point):
		for name in PANEL:
			if name!="" and _buttons[name].has_point(point): return name
		return ""
	for name in _buttons:
		if name not in PANEL and _buttons[name].has_point(point): return name
	if point.distance_to(_pad)<108.*_scale: return "MOVE"
	if point.x>=_bounds.get_center().x: return "AIM"
	return ""

func _stick(delta:Vector2)->Vector2:
	var length := delta.length()/_scale
	if length<9.: return Vector2.ZERO
	return delta.normalized()*minf(1.,(length-9.)/63.)

func _sync():
	axes = Vector3.ZERO
	steer = Vector2.ZERO
	_show_aim = false
	var held := {}
	for finger in _fingers.values():
		held[finger.action] = true
		if finger.action=="MOVE":
			var v := _stick(finger.pos-_pad)
			axes.x = v.x
			axes.z = -v.y
		# A dedicated steering thumb takes precedence over dragging FIRE.
		if finger.action=="AIM" or (finger.action=="FIRE" and not held.has("AIM")):
			_aim_origin = finger.origin
			steer = _stick(finger.pos-finger.origin)
			_show_aim = finger.action=="AIM" or steer!=Vector2.ZERO
	axes.y = float(held.has("UP"))-float(held.has("DOWN"))
	roll = float(held.has("ROLL L"))-float(held.has("ROLL R"))
	boost = held.has("BOOST")
	drift = held.has("DRIFT")
	track = held.has("TRACK")
	goal = held.has("GOAL")
	fire = held.has("FIRE")
	salvo = held.has("SALVO")
	port = held.has("HAVEN")
	deck = held.has("AEGIS")

func input(g,e:InputEvent,rect:Rect2)->bool:
	if not (e is InputEventScreenTouch or e is InputEventScreenDrag): return false
	_layout(rect)
	if e is InputEventScreenDrag:
		if not _fingers.has(e.index): return false
		_fingers[e.index].pos = e.position
		_sync()
		return true
	if not e.pressed or e.canceled:
		var captured := _fingers.erase(e.index)
		_sync()
		return captured
	if not rect.has_point(e.position): return false
	var action := _action(e.position)
	if action=="": return false
	_fingers[e.index] = {"action":action,"pos":e.position,"origin":e.position}
	if action in ["MORE","CLOSE"]:
		expanded = not expanded
		if not expanded:
			for id in _fingers.keys():
				if _fingers[id].action in PANEL: _fingers.erase(id)
	_sync()
	if action=="FIRE": g.click = true
	elif action in KEYS: g.touch_key(KEYS[action],action.begins_with("LINK "))
	return true

func _ring(h,center:Vector2,v:Vector2):
	h.draw_circle(center,86.*_scale,Color(h.INK,.44))
	h.draw_arc(center,85.*_scale,0.,TAU,48,h.FAINT,2.,true)
	for i in 4:
		var d := Vector2.RIGHT.rotated(i*PI*.5)*_scale
		h.draw_line(center+d*68,center+d*81,h.AQUA,2.,true)
	var knob := center+v*65.*_scale
	h.draw_circle(knob,32.*_scale,Color(h.AQUA,.21))
	h.draw_arc(knob,32.*_scale,0.,TAU,32,h.AQUA,2.,true)

func draw(h,rect:Rect2):
	_layout(rect)
	var g = h.g
	_ring(h,_pad,Vector2(axes.x,-axes.z))
	if axes.x==0 and axes.z==0:
		h.label("MOVE",_pad+Vector2.DOWN*6,roundi(16*_scale),h.ICE,.5)
	var aim := rect.end-Vector2(258,115)*_scale
	if not _show_aim:
		h.draw_arc(aim,59.*_scale,0.,TAU,40,h.FAINT,2.,true)
		h.label("AIM",aim+Vector2.DOWN*6,roundi(18*_scale),h.ICE,.5)
	if expanded:
		h.draw_rect(_panel,h.INK)
		h.draw_rect(_panel,h.FAINT,false,2.)
	var cap := _buttons["HYPER"] as Rect2
	var row := cap.position+Vector2(0,-31)
	h.draw_rect(Rect2(row,Vector2(214,27)),h.INK)
	h.label("%d EN"%g.reactor.energy,row+Vector2(8,20),16,h.AQUA)
	h.meter(row+Vector2(82,11),124,6,g.reactor.energy*.01,h.AQUA,5)
	var held := {}
	for finger in _fingers.values(): held[finger.action] = true
	for name in _buttons:
		if not expanded and name in PANEL: continue
		var box:Rect2 = _buttons[name]
		var center := box.get_center()
		var active := held.has(name)
		var title:String = name
		var detail := ""
		var tint:Color = h.AQUA
		match name:
			"BURN L","BURN R":
				if g.p.dash_cd>0: title = "%.1fs"%g.p.dash_cd
				if g.p.reserve<.35 or g.p.locked: tint = h.RED
			"HYPER":
				if g.drive.active(): title = "BRAKE"
				elif g.drive.cooldown>0.: title = "%.1fs"%g.drive.cooldown
				elif g.reactor.energy<35: tint = h.RED
			"FEED":
				if g.reactor.energy<40: tint = h.RED
			"ASSIST": active = not g.p.free_flight
			"POWER": title = "POWER" if not g.p.priority else g.p.GRID[g.p.priority]
			"MORE": title = "CLOSE" if expanded else "MORE"
			"WARP":
				if g.jump.window>0:
					title = "RETURN"
					detail = "%.1fs"%g.jump.window
				elif g.jump.cooldown>0: detail = "%.1fs"%g.jump.cooldown
			"ARC":
				if g.charge<1.: detail = "%d%%"%int(100*g.charge)
			"SKILL":
				if g.encounter.skill_cd>0: detail = "%.1fs"%g.encounter.skill_cd
			"SALVO":
				if g.salvo.cooldown>0: detail = "%.1fs"%g.salvo.cooldown
				elif g.salvo.scanning: detail = "%d / 6"%g.salvo.locks.size()
			"LINK": active = g.linked
			"LINK 1","LINK 2","LINK 3","LINK 4": active = g.arsenal.is_linked(KEYS[name]-KEY_1)
			"PULSE","LANCE","NOVA","STASIS": active = not g.linked and g.arsenal.index==KEYS[name]-KEY_1
			"FIRE":
				tint = h.RED if g.jammed else h.AMBER
				if g.jammed: title = "HOT"
			"BOOST":
				if g.p.locked: tint = h.RED
		var fill := Color(tint,.48) if active else Color(h.INK,.74)
		if name=="FIRE":
			h.draw_circle(center,box.size.x*.5,fill)
			h.draw_arc(center,box.size.x*.5,0.,TAU,48,tint,3.,true)
			h.draw_arc(center,box.size.x*.43,-PI*.5,-PI*.5+TAU*minf(1.,g.heat),48,h.RED,5.,true)
		else:
			h.draw_rect(box,fill)
			h.draw_rect(box,tint if active else h.FAINT,false,2.)
			if name=="BOOST": h.meter(box.position+Vector2(8,box.size.y-11),box.size.x-16,4,g.p.reserve,tint)
		if detail!="":
			h.label(detail,center+Vector2.DOWN*23*_scale,roundi(16*_scale),h.ICE,.5)
			center.y -= 10*_scale
		h.label(title,center+Vector2.DOWN*6*_scale,roundi((24 if name=="FIRE" else 18)*_scale),h.ICE if active else tint,.5)
	if _show_aim: _ring(h,_aim_origin,steer)
