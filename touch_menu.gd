extends RefCounted
## Menu actions follow the same validation and save paths as keyboard input.
const BAR := 76.
var finger := -1
var start := Vector2.ZERO
var mode := ""
var held := -1

func reset():
	finger = -1
	held = -1
	mode = ""

func buttons(g)->Array:
	if g.result!="": return [["Exit",KEY_ESCAPE]]
	match g.mode:
		"title":
			return [["Settings",KEY_F2],["Contracts",KEY_K],["Market",KEY_M],["Hangar",KEY_H],
				["Shipyard",KEY_Y],["Squad",KEY_L],["Carrier ON" if g.career.carrier else "Carrier OFF",KEY_O],["Launch",KEY_ENTER]]
		"pause":
			return [["Menu",KEY_M],["Restart",KEY_T],["Settings",KEY_F2],["Sensitivity −",KEY_MINUS],["Sensitivity +",KEY_EQUAL],["Resume",KEY_ESCAPE]]
		"settings":
			return [["English" if g.lang.japanese else "日本語",KEY_F3],["Revert",KEY_ESCAPE],["Defaults",KEY_R],["Decrease",KEY_LEFT],["Increase",KEY_RIGHT],["Save",KEY_ENTER]]
		"market":
			return [["Back",KEY_ESCAPE],["Swap route",KEY_DOWN],["Load −",KEY_LEFT],["Load +",KEY_RIGHT],["Buy & launch",KEY_ENTER]]
		"contracts": return [["Back",KEY_ESCAPE],["Previous",KEY_UP],["Next",KEY_DOWN],["Sign order",KEY_ENTER]]
		"hangar": return [["Back",KEY_ESCAPE],["Previous",KEY_UP],["Next",KEY_DOWN],["Install",KEY_ENTER]]
		"yard": return [["Back",KEY_ESCAPE],["Previous",KEY_UP],["Next",KEY_DOWN],["Buy / equip",KEY_ENTER]]
		"roster":
			return [["Back",KEY_ESCAPE],["Unit ↑",KEY_UP],["Unit ↓",KEY_DOWN],["Recruit",KEY_N],
				["Deploy all",KEY_A],["Reserve all",KEY_S],["Small crew",KEY_D],["< Option",KEY_LEFT],["Option >",KEY_RIGHT],["Confirm",KEY_ENTER]]
		"draft": return [["Menu",KEY_M],[g.encounter.perks[0],KEY_1],[g.encounter.perks[1],KEY_2],[g.encounter.perks[2],KEY_3]]
		"clear": return [["Menu",KEY_M],["Replay",KEY_T],["Hangar",KEY_H],["Upgrade" if g.hunt else "Next sector",KEY_ENTER]]
		"lost","win": return [["Menu",KEY_M],["Replay",KEY_T]]
	return []

func button_rect(rect:Rect2,count:int,i:int)->Rect2:
	var width := rect.size.x/count
	return Rect2(rect.position.x+i*width+4.,rect.end.y-BAR+6.,width-8.,BAR-12.)

func button_at(rect:Rect2,count:int,p:Vector2)->int:
	for i in count:
		if button_rect(rect,count,i).has_point(p): return i
	return -1

func draw(h,rect:Rect2):
	var actions := buttons(h.g)
	h.draw_rect(Rect2(rect.position.x,rect.end.y-BAR,rect.size.x,BAR),h.INK)
	for i in actions.size():
		var box := button_rect(rect,actions.size(),i)
		var primary:bool = actions[i][1] in [KEY_ENTER,KEY_1,KEY_2,KEY_3] or (h.g.mode=="pause" and actions[i][1]==KEY_ESCAPE)
		var tint:Color = h.AQUA if primary or held==i else h.STEEL
		h.draw_rect(box,Color(tint,.43 if held==i else (.21 if primary else .1)))
		h.draw_rect(box,Color(tint,.85 if primary else .36),false,2.)
		var n := 19 if box.size.x>=138 else 16
		if actions[i][1]==KEY_F3 and not h.g.lang.japanese:
			h.draw_string(h.JP,box.get_center()+Vector2(-1.5*n,6),"日本語",HORIZONTAL_ALIGNMENT_LEFT,-1,n,tint)
		else: h.label(actions[i][0],box.get_center()+Vector2.DOWN*6,n,tint,.5)

func input(g,e,rect:Rect2)->bool:
	if not e is InputEventScreenTouch: return false
	if e.canceled:
		if e.index==finger: reset()
		return true
	if e.pressed:
		if finger<0 and rect.has_point(e.position):
			finger = e.index
			mode = g.mode
			start = e.position
			held = button_at(rect,buttons(g).size(),start)
		return true
	if finger!=e.index: return true
	var actions := buttons(g)
	var key := 0
	var tap:bool = mode==g.mode and rect.has_point(e.position) and start.distance_to(e.position)<32.
	if tap and held>=0 and held==button_at(rect,actions.size(),e.position):
		key = actions[held][1]
	var direct:bool = held<0 and mode==g.mode and start.y<rect.end.y-BAR and g.result==""
	reset()
	if key: g.touch_key(key)
	elif direct:
		var size:Vector2 = g.get_viewport().get_visible_rect().size
		var scale := size/Vector2(rect.size.x,rect.size.y-BAR)
		var pos := (start-rect.position)*scale
		if tap: select_at(g,pos,size)
		elif g.mode=="roster" and Rect2(size*.5-Vector2(584,198),Vector2(524,416)).has_point(pos):
			var delta:Vector2 = (start-e.position)*scale
			if absf(delta.y)>absf(delta.x):
				var c = g.career
				c.select_member(clampi(c.member+roundi(delta.y/52.),0,c.roster.size()))
	return true

func move_cursor(g,current:int,target:int):
	for i in absi(target-current):
		g.touch_key(KEY_UP if current>target else KEY_DOWN)

func select_at(g,p:Vector2,size:Vector2):
	var c = g.career
	var mid := size*.5
	var v := p-mid
	var q := v+Vector2(564,295)
	match g.mode:
		"title":
			if Rect2(54,mid.y-96,444,138).has_point(p):
				g.touch_key(KEY_1+int((v.y+96)/46))
			elif Rect2(54,mid.y+135,444,55).has_point(p):
				g.touch_key(KEY_ENTER if p.x<231 else (KEY_E if p.x<357 else KEY_J))
			elif Rect2(size.x-398,40,362,145).has_point(p):
				g.touch_key(KEY_LEFT if p.x<size.x-280 else KEY_RIGHT)
			elif Rect2(size.x-430,size.y-210,394,168).has_point(p):
				g.touch_key([KEY_K,KEY_M,KEY_H,KEY_Y,KEY_L,KEY_O][int((p.y-size.y+210)/28)])
			elif Rect2(54,mid.y+217,138,42).has_point(p): g.touch_key(KEY_F2)
		"pause":
			if Rect2(-538,235,162,52).has_point(v): g.touch_key(KEY_ESCAPE)
		"yard":
			if Rect2(55,mid.y-228,491,215).has_point(p):
				move_cursor(g,c.preview,int((v.y+228)/43))
		"hangar":
			if Rect2(55,mid.y-210,550,371).has_point(p):
				move_cursor(g,c.selected,int((v.y+210)/53))
		"contracts":
			if Rect2(0,114,450,408).has_point(q):
				move_cursor(g,g.board.cursor,int((q.y-114)/68))
		"settings": g.settings.touch(g,p)
		"market":
			var m = g.market
			for i in 3:
				if i!=m.port and i!=m.destination and Rect2(m.PORTS[i]-Vector2(90,43),Vector2(180,130)).has_point(v+Vector2(560,204)):
					g.touch_key(KEY_DOWN)
					return
			if Rect2(70,-60,490,70).has_point(v):
				var count := 1+int((v.x-70)*m.capacity(g)/490.)
				for i in absi(count-m.units): g.touch_key(KEY_LEFT if count<m.units else KEY_RIGHT)
		"roster":
			var o := v+Vector2(584,310)
			if Rect2(0,112,524,416).has_point(o):
				var unit:int = c.offset+int((o.y-112)/52)
				if unit<=c.roster.size(): c.select_member(unit)
			elif c.member<c.roster.size() and Rect2(580,125,588,129).has_point(o):
				for i in posmod(int((o.y-125)/43)-c.row,3): g.touch_key(KEY_TAB)
			elif Rect2(580,310,588,65).has_point(o):
				g.touch_key(KEY_LEFT if o.x<874 else KEY_RIGHT)
			elif Rect2(580,438,588,52).has_point(o): g.touch_key(KEY_ENTER)
		"draft":
			if Rect2(-285,-67,570,138).has_point(v): g.touch_key(KEY_1+int((v.y+67)/46))
		"clear":
			if Rect2(-230,199,460,51).has_point(v):
				g.touch_key(KEY_ENTER if v.x<0 else (KEY_H if v.x<125 else KEY_M))
		"lost","win":
			if Rect2(-145,199,290,51).has_point(v): g.touch_key(KEY_T if v.x<0 else KEY_M)
