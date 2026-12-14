extends Control

const AQUA = Color("68f4ee")
const ICE = Color("e8f6ff")
const AMBER = Color("ffca65")
const RED = Color("ff675f")
const INK = Color("040d1ae7")
const STEEL = Color("a0b9ce")
const FAINT = Color("9fc7de70")

var g
var dock = preload("res://dock.gd").new()
var clock := 0.0
var shade := GradientTexture1D.new()

func _ready():
	mouse_filter = MOUSE_FILTER_IGNORE
	shade.gradient = Gradient.new()
	shade.gradient.offsets = PackedFloat32Array([0.0,0.31,0.66,1.0])
	shade.gradient.colors = PackedColorArray([Color("030917fe"),Color("071225eb"),Color("06142317"),Color("06142300")])

func _process(dt):
	clock += dt
	queue_redraw()

func label(s:String,p:Vector2,n:=16,c:=ICE,anchor:=0.0):
	var f := ThemeDB.fallback_font
	p.x -= anchor*f.get_string_size(s,HORIZONTAL_ALIGNMENT_LEFT,-1,n).x
	draw_string_outline(f,p.round(),s,HORIZONTAL_ALIGNMENT_LEFT,-1,n,4,Color(0.02,0.05,0.09,0.66*c.a))
	draw_string(f,p.round(),s,HORIZONTAL_ALIGNMENT_LEFT,-1,n,c)

func trace(points:Array,c:Color,width:=1.5):
	draw_polyline(PackedVector2Array(points),c,width,true)

func meter(p:Vector2,w:float,h:float,ratio:float,color:Color,count:=1):
	draw_rect(Rect2(p-Vector2.ONE,Vector2(w+2,h+2)),INK)
	for i in count:
		var v := w/count
		var origin := p+Vector2.RIGHT*v*i
		draw_rect(Rect2(origin,Vector2(v-2,h)),Color(STEEL,0.28))
		draw_rect(Rect2(origin,Vector2((v-2)*clampf(ratio*count-i,0,1),h)),color)

func title(p:Vector2):
	# Custom stencil lettering on a 5 by 6 grid.
	var strokes := {
		"S":["50100102134354554606"],
		"T":["0050","2026"],
		"A":["060110405156","1434"],
		"R":["06004051524303","2356"],
		"F":["060050","0333"],
		"L":["000656"]
	}
	for ch in "STARFALL":
		for segment in strokes[ch]:
			var v := []
			for j in range(0,segment.length(),2):
				var y := int(segment[j+1])
				v.append(p+Vector2(8*int(segment[j])+1.6*(6-y),y*8))
			trace(v,ICE,6)
		p.x += 56

func menu():
	var y := size.y/2
	var paused:bool = g.mode=="pause"
	draw_texture_rect(shade,Rect2(Vector2.ZERO,size),false)
	for i in 3:
		var a := Vector2(55+i*11,y-284)
		draw_colored_polygon([a,a+Vector2(8,0),a+Vector2(0,16),a+Vector2(-8,16)],AQUA)
	label("S L I P S T R E A M      /      F L I G H T    O P S",Vector2(102,y-270),14,AQUA)
	title(Vector2(52,y-230))
	draw_line(Vector2(54,y-150),Vector2(497,y-150),FAINT)
	if not paused:
		var a = g.career
		var right := Vector2(size.x-398,40)
		draw_rect(Rect2(right,Vector2(362,181)),Color("040d1ad9"))
		draw_rect(Rect2(right,Vector2(3,181)),AMBER)
		label("AI     <   "+a.LEVELS[a.level]+"   >",right+Vector2(20,32),18,ICE)
		label("×%.2f CR"%a.MULT[a.level],right+Vector2(341,32),17,AMBER,1)
		label(a.INFO[a.level],right+Vector2(20,61),14,STEEL)
		label("RECORD   %07d"%a.records[a.level],right+Vector2(20,95),15,AQUA)
		var first:bool = (a.medals[a.level] & (1<<g.sector))==0
		label("+%d FIRST CLEAR"%a.BONUS[a.level] if first else "CLEARED",right+Vector2(341,95),14,AMBER,1)
		label("LEFT / RIGHT     Change difficulty",right+Vector2(20,127),14,STEEL)
		label(a.title(),right+Vector2(20,160),16,AQUA)
		label("%d CR"%a.cash,right+Vector2(341,160),18,ICE,1)
		label("SELECT   SECTOR",Vector2(54,y-114),14,STEEL)
		for i in 3:
			var pos := Vector2(54,y-96+i*46)
			var on:bool = i==g.sector
			if on:
				draw_rect(Rect2(pos,Vector2(444,42)),Color(AQUA,0.13))
				draw_rect(Rect2(pos,Vector2(3,42)),AQUA)
			label("0%d"%(i+1),pos+Vector2(18,28),17,AQUA if on else STEEL)
			label(g.NAMES[i],pos+Vector2(74,28),18,ICE if on else STEEL)
		label("[1 – 3]   Select       [ENTER]   Launch       [E]   Endless",Vector2(54,y+84),16,AQUA)
		label("Skim obstacles to build charge. Press R at 100%.",Vector2(54,y+139),17,ICE)
		label("Hold F for guidance or RMB to pursue a target.",Vector2(54,y+167),16,STEEL)
		label("H    HANGAR    /    Upgrade equipment",Vector2(54,y+207),17,AMBER)
		label("ESC   Quit      /      F11   Fullscreen      /      ESC   In-flight help",Vector2(54,y+242),14,STEEL)
		label("HIGH SCORE      %07d"%g.best,Vector2(54,y+290),15,AMBER)
		var panel := Vector2(size.x-430,size.y-252)
		draw_rect(Rect2(panel,Vector2(394,222)),INK)
		draw_rect(Rect2(panel,Vector2(3,222)),AQUA)
		var entries := [a.standing()+"    /    %d CR per unit"%a.rate(),
			"Y    Shipyard   /   "+a.FRAMES[a.frame]+"     L    Squad   ×%d"%a.active_count(),
			"O    Carrier    "+("AEGIS" if a.carrier else "OFF")+"      J    Boss hunt",
			"K    "+g.DEALS[g.contract],
			"D unlocks Solo    /    B unlocks Express",
			"P    Fly to HAVEN to sell and repair",
			"U    Skill     G    Warp     N    Lock     I    Link fire"]
		for i in entries.size():
			label(entries[i],panel+Vector2(16,28+i*29),14,[AMBER,ICE,AQUA,AMBER,STEEL,ICE,AQUA][i])
	else:
		label("PAUSED    /    "+g.NAMES[g.sector],Vector2(54,y-104),19,AQUA)
		var controls := [
			"Mouse   Turn      W / S   Throttle      A / D   Strafe",
			"Q / E   Roll      Space / C   Vertical      V   View",
			"Shift   Boost      Ctrl   Drift      X   Reverse",
			"LMB   Pulse      R   Discharge      Tab   Cycle target",
			"Hold RMB   Chase      Hold F   Follow objective",
			"F11   Fullscreen      − / +   Sensitivity    %.1f"%g.sense]
		for i in controls.size():
			label(controls[i],Vector2(54,y-48+i*39),16,ICE)
		label("1–4   Abilities      B   Ascension      H   Hangar at title",Vector2(54,y+151),16,AQUA)
		label("Z   Wing orders     G   Warp / return     U   Frame skill",Vector2(54,y+190),16,AQUA)
		label("Hold N / MMB then release    I   Link fire    P   Haven",Vector2(54,y+224),16,AQUA)
		label("ESC   Resume       T   Restart       M   Menu",Vector2(54,y+263),18,AQUA)

func hangar():
	var a = g.career
	var x := 55.
	var y := size.y/2-300
	draw_rect(Rect2(28,y-16,605,640),Color("030b1ef5"))
	draw_rect(Rect2(28,y-16,3,640),AQUA)
	label("HANGAR",Vector2(x,y+35),34,ICE)
	label("%d CR"%a.cash,Vector2(x+545,y+35),25,AMBER,1)
	label("PERMANENT MODULES     /     "+a.title(),Vector2(x,y+71),15,STEEL)
	for i in 6:
		var o := Vector2(x,y+98+i*59)
		var chosen:bool = i==a.selected
		var col:Color = AMBER if i==5 else AQUA
		var full:bool = a.ranks[i]==a.limit(i)
		draw_rect(Rect2(o,Vector2(550,51)),Color(col,.19 if chosen else .048))
		if chosen: draw_rect(Rect2(o,Vector2(3,51)),col)
		label(a.GEAR[i],o+Vector2(18,33),17,col if chosen else ICE)
		meter(o+Vector2(214,21),118,9,float(a.ranks[i])/a.limit(i),col,a.limit(i))
		var price := "MAX" if full else "%d CR"%a.cost(i)
		if i==5 and a.cleared()<3: price = "LOCKED     %d / 3"%a.cleared()
		label(price,o+Vector2(527,33),16,col,1)
	label(a.DETAILS[a.selected],Vector2(x,y+482),17,ICE)
	if a.selected==5: label("Clear all 3 sectors at any level.  Cost 1,800 CR.",Vector2(x,y+509),15,AMBER)
	label(a.feedback,Vector2(x,y+545),15,AMBER)
	label("UP / DOWN    Select       ENTER    Install       ESC    Back",Vector2(x,y+592),16,AQUA)
	label("SERAPH    /    ASCENSION" if a.ranks[5] else "SF–01    /    SLIPSTREAM",Vector2(size.x-45,y+595),16,AMBER,1)

func summary():
	var p := size/2
	draw_rect(Rect2(Vector2.ZERO,size),Color("030b1dcb"))
	var color:Color = RED if g.mode=="lost" else AQUA
	label(g.NAMES[g.sector],p-Vector2(0,123),18,color,0.5)
	label({"lost":"SIGNAL LOST","clear":"SECTOR CLEAR","win":"MISSION COMPLETE"}[g.mode],p-Vector2(0,33),54,ICE,0.5)
	draw_line(p-Vector2(207,0),p+Vector2(207,0),color)
	label("SCORE   %07d      /      BEST   %07d"%[g.points,g.best],p+Vector2(0,52),20,ICE,0.5)
	var a = g.career
	if not a.last.is_empty():
		var r = a.last
		label("%s     /     ×%.2f     /     +%d CR"%[a.LEVELS[a.level],a.MULT[a.level],a.earned],p+Vector2.DOWN*95,22,AMBER,.5)
		var data := "BASE %d    +    KILLS %d    /    FIRST CLEAR +%d"%[r.base,r.bounty,r.extra]
		if g.endless: data = "WAVES CLEARED   %d    /    FINAL BOUNTY   %d"%( [g.round_no-1,r.amount] )
		if r.get("deal",0)>0: data += "    /    CONTRACT +%d"%r.deal
		label("SOLD %d CR     /     EXTRACTED %d CR     /     LOST %d units"%[g.banked,r.get("cargo",0),r.get("lost",0)],p+Vector2.UP*173,16,STEEL,.5)
		label(("PROMOTED    " if a.grade()>g.start_grade else "")+a.standing(),p+Vector2.UP*212,21,AMBER,.5)
		label(data,p+Vector2.DOWN*130,15,STEEL,.5)
		label("WALLET    %d CR      /      %s"%[a.cash,a.title()],p+Vector2.DOWN*166,16,AQUA,.5)
	label("ENTER    Next sector      H    Hangar      M    Menu" if g.mode=="clear" else "T    Replay          M    Menu",p+Vector2(0,230),18,color,0.5)

func beacon(world:Vector3,foe:Dictionary={}):
	var center := size/2
	var goal := foe.is_empty()
	var lock:bool = not goal and foe==g.target
	var color:Color = AMBER if goal else (RED if lock else Color("ff8871cc"))
	var d:float = world.distance_to(g.p.position)
	var q:Vector3 = g.cam.to_local(world)
	var pos:Vector2 = g.cam.unproject_position(world)
	if q.z>=0 or not Rect2(Vector2(32,66),size-Vector2(64,144)).has_point(pos):
		var a := Vector2(q.x,-q.y)
		if a.length_squared()<0.01: a=Vector2.DOWN
		a=a.normalized()
		pos=center+a*size*(0.36 if goal else 0.32)
		var r := 12 if lock or goal else 6
		trace([pos-a*r+a.orthogonal()*r*0.65,pos,pos-a*r-a.orthogonal()*r*0.65],color,3 if goal or lock else 2)
		if goal or lock:
			label(("NAV   " if goal else "")+"%d m"%d,pos-a*38+Vector2.DOWN*5,13,color,0.5)
		return
	if goal:
		var r := 16+sin(3*clock)*2
		trace([pos+Vector2.UP*r,pos+Vector2.RIGHT*r,pos+Vector2.DOWN*r,pos+Vector2.LEFT*r,pos+Vector2.UP*r],AMBER,2)
		label("NAV    %d m"%d,pos+Vector2.UP*26,14,AMBER,0.5)
	elif lock:
		for i in 4:
			var a := Vector2.RIGHT.rotated(i*PI/2)
			var v := pos+(a+a.orthogonal())*21
			trace([v-a*12,v,v-a.orthogonal()*12],RED,2)
		meter(pos+Vector2(-24,-31),48,4,float(foe.hp)/foe.max,RED)
		label("%d m"%d,pos+Vector2.DOWN*40,14,ICE,0.5)
	else:
		trace([pos+Vector2(-6,-11),pos+Vector2(0,-6),pos+Vector2(6,-11)],color,2)

func play():
	var c := size/2
	if g.hurt>0:
		draw_rect(Rect2(Vector2.ZERO,size),Color(RED,0.32*g.hurt))
	for foe in g.foes:
		if is_instance_valid(foe.node): beacon(foe.node.position,foe)
	var dest:Vector3 = g.objective()
	if dest.is_finite() and not g.hunt: beacon(dest)
	g.orbital.draw(self)
	g.salvo.draw(self)
	var e = g.encounter
	if not e.boss.is_empty():
		label(e.boss.intent+"    /    PHASE %d"%e.phase,Vector2(c.x,44),17,RED,.5)
		meter(Vector2(c.x-165,56),330,8,float(e.boss.hp)/e.boss.max,RED,3)
		if e.warning!="": label(e.warning+"   %.1f"%e.warning_time,Vector2(c.x,95),17,AMBER,.5)
	var warp := "READY"
	if g.jump.windup>0: warp = "SPOOLING"
	elif g.jump.window>0: warp = "RETURN   %.1fs"%g.jump.window
	elif g.jump.cooldown>0: warp = "%.1fs"%g.jump.cooldown
	label("G    WARP    /    "+warp,Vector2(35,size.y-196),14,AQUA)
	label("U    "+g.career.SKILLS[g.career.frame]+("   %.1fs"%e.skill_cd if e.skill_cd>0 else "   READY"),Vector2(35,size.y-169),14,ICE)
	label("P    HAVEN    /    %d m    /    SELL %d CR"%[g.p.position.distance_to(g.orbital.station.position),g.salvage*g.career.rate()],Vector2(46,131),14,AMBER)
	if g.contract and not g.endless:
		label(g.DEALS[g.contract],Vector2(46,157),13,AQUA if g.contract_met() else STEEL)
	var loadout = g.arsenal
	for i in 4:
		var o := Vector2(c.x-212+i*107,size.y-121)
		var active:bool = loadout.index==i
		var color := AQUA if active else STEEL
		draw_rect(Rect2(o,Vector2(103,27)),INK)
		var line:String = str(i+1)+"  "+(loadout.NAMES[i] if loadout.timers[i]<.14 else "%.1fs"%loadout.timers[i])
		label(line,o+Vector2(51,19),14,color,.5)
		meter(o+Vector2(0,27),103,3,1.-loadout.timers[i]/loadout.PERIOD[i],color)
	if g.career.ranks[5]:
		var action := "B    ASCEND"
		if loadout.ultimate_cd>0: action = "B   %.1fs"%loadout.ultimate_cd
		if loadout.overdrive>0: action = "ASCENSION    %.1fs"%loadout.overdrive
		label(action,Vector2(size.x-35,size.y-174),16,AMBER,1)
	if not g.target.is_empty():
		label(g.career.LEVELS[g.career.level]+"    /    "+(e.SPECIAL[g.target.type]+"   " if g.target.type in [0,1,2] else "")+g.target.intent,Vector2(46,104),13,STEEL)
	var roll := atan2(g.cam.basis.x.y,g.cam.basis.y.y)
	for i in [-1,1]:
		var a:Vector2 = Vector2.RIGHT.rotated(roll)*i
		draw_line(c+a*52,c+a*104,FAINT,1.2,true)
		draw_line(c+a*104,c+a*104+Vector2.DOWN.rotated(roll)*5,FAINT,1.2,true)
		var angle := PI if i<0 else 0.0
		draw_arc(c,32,angle-0.57,angle+0.57,18,Color(AQUA,0.75),1.4,true)
		draw_line(c+Vector2(i*9,0),c+Vector2(i*20,0),ICE,2,true)
	draw_circle(c,2.4,ICE)
	if g.confirm>0:
		for i in 4:
			var a := Vector2.RIGHT.rotated(PI*(0.25+i*0.5))
			draw_line(c+a*8,c+a*16,AMBER,2.5,true)
	if g.notice>0: label(g.banner,c-Vector2(0,104),18,AMBER,0.5)
	draw_rect(Rect2(29,28,3,51),AQUA)
	var chapter:String = ("ENDLESS") if g.endless else g.NAMES[g.sector]
	label(chapter,Vector2(46,45),16,AQUA)
	label(g.task(),Vector2(46,76),18)
	label("%07d"%g.points,Vector2(size.x-36,52),26,ICE,1)
	label("%d HOSTILES    /    %d FPS"%[g.foes.size(),Engine.get_frames_per_second()],Vector2(size.x-36,78),14,STEEL,1)
	var next_order:String = "INTERCEPT" if g.order else "FOCUS FIRE"
	var status:String = ("%.1f s"%g.order_cd) if g.order_cd>0 else next_order
	label("Z    WING ×%d   /   "%g.friends.size()+status,Vector2(35,size.y-143),14,AQUA)
	if g.chain>1: label("CHAIN    ×%d"%g.chain,Vector2(size.x-35,114),18,AMBER,1)
	if g.p.pivot_cd>0: label("FLIP    %.1f"%g.p.pivot_cd,Vector2(size.x-35,size.y-143),14,STEEL,1)
	var p := Vector2(35,size.y-108)
	label("HULL    %03d"%ceili(g.hp),p,18,RED if g.hp<30 else ICE)
	meter(p+Vector2(0,11),206,8,g.hp/g.career.HULL[g.career.frame],RED if g.hp<30 else ICE,10)
	meter(p+Vector2(0,26),206,5,g.shield/g.career.max_shield(),AQUA,6)
	label("SHIELD    %02d"%ceili(g.shield),p+Vector2.DOWN*56,14,AQUA)
	p.x = size.x-240
	label("OVERHEAT" if g.jammed else ("I    LINKED    /    LMB" if g.linked else g.arsenal.NAMES[g.arsenal.index]+"   /   LMB"),p,16,RED if g.jammed else ICE)
	meter(p+Vector2.DOWN*11,206,7,g.heat,RED if g.heat>0.8 else AMBER,16)
	meter(p+Vector2.DOWN*26,206,5,g.charge,AQUA)
	label("R    DISCHARGE    %d%%"%int(g.charge*100),p+Vector2.DOWN*56,14,AQUA)
	p = Vector2(c.x,size.y-49)
	label("%03d m/s"%g.p.v.length(),p,19,ICE,0.5)
	meter(p+Vector2(-88,13),176,5,g.p.reserve,RED if g.p.locked else AQUA,8)
	if g.p.coasting or g.p.boosting:
		label("DRIFT" if g.p.coasting else "BOOST",p+Vector2.UP*28,14,AQUA,0.5)

func _draw():
	if not g or g.filming: return
	match g.mode:
		"title","pause": menu()
		"yard": dock.yard(self)
		"roster": dock.roster(self)
		"draft":
			draw_rect(Rect2(Vector2.ZERO,size),INK)
			label("CHOOSE A HUNT UPGRADE",size/2-Vector2(0,110),30,AQUA,.5)
			for i in 3:
				label("[%d]    "%(i+1)+g.encounter.perks[i],size/2+Vector2(0,i*46-36),20,ICE,.5)
			label("Lasts until you leave the hunt     /     M   Menu",size/2+Vector2(0,135),16,AMBER,.5)
		"hangar": hangar()
		"play": play()
		_: summary()
	if g.save_error: label("SAVE FAILED",Vector2(size.x*.5,30),18,RED,.5)
	if g.result!="":
		draw_rect(Rect2(0,90,size.x,46),INK)
		label(g.result,Vector2(size.x/2,119),16,ICE,0.5)
