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
const JP = preload("res://StarfallJP.otf")
func ui_font()->Font:
	return JP if g.lang.japanese else ThemeDB.fallback_font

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
	if g.lang.japanese and g.mode=="roster" and s=="RECRUIT": s = "募集"
	else: s = g.lang.local(s)
	var f := ui_font()
	if anchor: p.x -= anchor*f.get_string_size(s,HORIZONTAL_ALIGNMENT_LEFT,-1,n).x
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
	draw_texture_rect(shade,Rect2(Vector2.ZERO,size),false)
	if g.mode=="pause":
		pause_menu()
		return
	for i in 3:
		var a := Vector2(55+i*11,y-284)
		draw_colored_polygon([a,a+Vector2(8,0),a+Vector2(0,16),a+Vector2(-8,16)],AQUA)
	label("A R M A D A      /      F L I G H T    O P S",Vector2(102,y-270),14,AQUA)
	title(Vector2(52,y-230))
	draw_line(Vector2(54,y-150),Vector2(497,y-150),FAINT)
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
	label("Tap < or > to change difficulty" if g.mobile else "LEFT / RIGHT     Change difficulty",right+Vector2(20,127),14,STEEL)
	label(a.title(),right+Vector2(20,160),16,AQUA)
	label("%d CR"%a.cash,right+Vector2(341,160),18,ICE,1)
	label("SELECT   SECTOR",Vector2(54,y-114),14,STEEL)
	label("TAP TO SELECT" if g.mobile else "KEYS   1 – 3",Vector2(488,y-114),14,STEEL,1)
	for i in 3:
		var pos := Vector2(54,y-96+i*46)
		var on:bool = i==g.sector
		if on:
			draw_rect(Rect2(pos,Vector2(444,42)),Color(AQUA,0.13))
			draw_rect(Rect2(pos,Vector2(3,42)),AQUA)
		label("0%d"%(i+1),pos+Vector2(18,28),17,AQUA if on else STEEL)
		label(g.NAMES[i],pos+Vector2(74,28),18,ICE if on else STEEL)
		label(["RESCUE","ESCORT","BREACH"][i],pos+Vector2(426,28),14,AQUA if on else STEEL,1)
	var briefing := ["Recover four escape pods and reach the gate.",
		"Keep the freighter alive until it reaches the gate.",
		"Destroy three relays and fly through the core."]
	label(briefing[g.sector],Vector2(54,y+82),17,ICE)
	label("Hold GOAL to navigate or TRACK to pursue." if g.mobile else "Hold F for guidance or RMB to pursue a target.",Vector2(54,y+109),16,STEEL)
	draw_rect(Rect2(54,y+139,166,45),AQUA)
	draw_string(ui_font(),Vector2(69,y+167),g.lang.local("Launch" if g.mobile else "ENTER   Launch"),HORIZONTAL_ALIGNMENT_LEFT,-1,17,INK)
	label("Endless" if g.mobile else "E    Endless",Vector2(243,y+167),16,ICE)
	label("Boss hunt" if g.mobile else "J    Boss hunt",Vector2(370,y+167),16,ICE)
	label("Settings     /     Landscape touch controls" if g.mobile else "F2   Settings      /      F11   Fullscreen      /      ESC   Quit",Vector2(54,y+242),14,STEEL)
	label("HIGH SCORE      %07d"%g.best,Vector2(54,y+290),15,AMBER)
	var panel := Vector2(size.x-430,size.y-268)
	draw_rect(Rect2(panel,Vector2(394,238)),INK)
	draw_rect(Rect2(panel,Vector2(3,238)),AQUA)
	label(a.standing(),panel+Vector2(20,31),16,AMBER)
	var rank:int = a.grade()
	var progress := 1.
	if rank<6:
		var base:int = a.THRESHOLDS[rank]
		progress = float(a.reputation-base)/(a.THRESHOLDS[rank+1]-base)
	meter(panel+Vector2(20,46),356,4,progress,AMBER)
	var keys := ["K","M","H","Y","L","O"]
	var menus := ["Contracts","Market","Hangar","Shipyard","Squad","Carrier"]
	var states := [g.board.NAMES[g.contract],"%d CR / salvage"%a.rate(),
		"Upgrade modules",a.FRAMES[a.frame],"%d deployed"%a.active_count(),"AEGIS" if a.carrier else "OFF"]
	for i in keys.size():
		var row := panel+Vector2(20,78+i*28)
		label("›" if g.mobile else keys[i],row,15,AQUA)
		label(menus[i],row+Vector2.RIGHT*36,16,ICE)
		label(states[i],row+Vector2.RIGHT*354,14,STEEL,1)

func pause_menu():
	var o := size*.5-Vector2(538,282)
	draw_rect(Rect2(o-Vector2(34,26),Vector2(1144,616)),INK)
	label("PAUSED",o+Vector2(0,44),36)
	label(g.NAMES[g.sector]+"    /    "+g.task(),o+Vector2(1076,41),17,AQUA,1)
	var flight := [
		["Mouse","Turn"],["W / S","Accelerate / brake"],["A / D","Strafe • Double tap for side burn"],
		["Space / C","Rise / descend"],["Q / E","Roll"],["Shift / Ctrl / L","Boost / drift / assist"],
		["X","Reverse heading"],["V","Change view"],["Hold F","Follow objective"],
		["Hold P / O","Approach HAVEN / AEGIS"],["− / +","Sensitivity    %.1f"%g.sense]]
	var systems := [
		["LMB / 1–4","Fire / select system"],["I / Alt + 1–4","Link fire / toggle channels"],
		["Hold N or MMB","Lock, then release to fire"],["Tab / Hold RMB","Cycle / pursue target"],
		["R","Discharge at full charge"],["G","Warp / return within 3s"],
		["U / H / J","Skill / hyperdrive / transfer"],["B","Ascend with Seraph Core"],
		["Y / T / M","Formation / power / radar"],["Z","Focus fire / intercept"],["F2 / F11","Settings / fullscreen"]]
	if g.mobile:
		flight = [["MOVE","Slide sideways or change speed"],["AIM","Drag to turn"],["FIRE","Hold and drag to aim"],["BURN L / R","Side burn costs 35% boost"],["GOAL","Hold for objective guidance"],["TRACK","Follow selected target"],["BOOST","Accelerate"],["POWER","Cycle power priority"],["HAVEN","Hold to sell and refuel"],["AEGIS","Hold to resupply at carrier"],["Sensitivity","%.1f"%g.sense]]
		systems = [["SALVO","Hold to lock, release to fire"],["WARP","Return within 3 seconds"],["SKILL",g.career.SKILLS[g.career.frame]],["ARC","Discharge at full charge"],["FORM","Change formation"],["ORDER","Focus / intercept"],["FLIP","Reverse with momentum"],["VIEW / RADAR","Camera / radar range"],["LINK 1–4","Edit linked channels"],["DRIFT / ASSIST","Hold drift / toggle assist"],["HYPER / FEED","Drive / transfer 40 EN"]]
	for i in 2:
		var col := o+Vector2(i*565,106)
		label(["FLIGHT","SYSTEMS"][i],col,16,AMBER)
		draw_line(col+Vector2(0,15),col+Vector2(511,15),FAINT)
		var rows:Array = [flight,systems][i]
		for j in rows.size():
			var pos := col+Vector2(0,47+j*32)
			label(rows[j][0],pos,16,AQUA)
			label(rows[j][1],pos+Vector2.RIGHT*178,16)
	draw_line(o+Vector2(0,507),o+Vector2(1076,507),FAINT)
	label("Resume" if g.mobile else "ESC    Resume",o+Vector2(0,550),18,AQUA)
	label("Restarting or leaving forfeits unsold cargo." if g.mobile else "T    Restart      /      M    Menu      •      Unbanked cargo will be lost",o+Vector2(1076,550),16,AMBER,1)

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
		var o := Vector2(x,y+90+i*53)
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
	var r = g.reactor
	var row := Vector2(x,y+408)
	dock.stripe(self,row,550,49,AQUA,a.selected==6)
	label("GENERATOR",row+Vector2(18,32),17,AQUA if a.selected==6 else ICE)
	meter(row+Vector2(214,21),118,9,r.rank/3.,AQUA,3)
	label("MAX" if r.rank==3 else "%d CR"%r.PRICE[r.rank],row+Vector2(527,32),16,AMBER,1)
	label("Generator +2 EN/s per rank. Powers drive and transfer." if a.selected==6 else a.DETAILS[a.selected],Vector2(x,y+482),17,ICE)
	if a.selected==5: label("Clear all 3 sectors at any level.  Cost 1,800 CR.",Vector2(x,y+509),15,AMBER)
	label(a.feedback,Vector2(x,y+545),15,AMBER)
	label("Tap a module, then Install." if g.mobile else "UP / DOWN    Select       ENTER    Install       ESC    Back",Vector2(x,y+592),16,AQUA)
	label("SERAPH    /    ASCENSION" if a.ranks[5] else "SF–%02d    /    "%(a.frame+1)+a.FRAMES[a.frame],Vector2(size.x-45,y+595),16,AMBER,1)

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
		var promoted:bool = a.grade()>g.start_grade
		if promoted:
			var tint := Color(AMBER,.1+.04*sin(clock*3.))
			draw_rect(Rect2(p-Vector2(330,246),Vector2(660,50)),tint)
			for i in 2:
				var edge := p+Vector2(300*(i*2-1),-221)
				trace([edge+Vector2(-12,4),edge+Vector2.UP*4,edge+Vector2(12,4)],AMBER,3)
		var standing:String = ("PROMOTED    " if promoted else "")+a.standing()
		if r.rep>0: standing += "    +%d"%r.rep
		label(standing,p+Vector2.UP*212,21,AMBER,.5)
		if g.contract and not g.endless:
			var result := "COMPLETE" if r.has("deal") else "UNFULFILLED"
			if r.has("client_upgrade"): result += "    /    "+r.client_upgrade
			label(g.board.NAMES[g.contract]+"    /    "+result,p+Vector2.UP*267,15,AQUA if r.has("deal") else STEEL,.5)
		label(data,p+Vector2.DOWN*130,15,STEEL,.5)
		label("WALLET    %d CR      /      %s"%[a.cash,a.title()],p+Vector2.DOWN*166,16,AQUA,.5)
	if not g.mobile: label("ENTER    Next sector      H    Hangar      M    Menu" if g.mode=="clear" else "T    Replay          M    Menu",p+Vector2(0,230),18,color,0.5)

func beacon(world:Vector3,foe:Dictionary={}):
	var center := size/2
	var goal := foe.is_empty()
	var lock:bool = not goal and foe==g.target
	var color:Color = AMBER if goal else (RED if lock else Color("ff8871cc"))
	var d:float = world.distance_to(g.p.position)
	var q:Vector3 = g.cam.to_local(world)
	var pos:Vector2 = g.cam.unproject_position(world)
	if q.z>=0 or not Rect2(Vector2(75,72),size-Vector2(150,194)).has_point(pos):
		var a := Vector2(q.x,-q.y)
		if a.length_squared()<0.01: a=Vector2.DOWN
		a=a.normalized()
		# Clip the bearing against an inset frame without stretching diagonals.
		var bounds := size*(0.36 if goal else 0.31)
		pos = center+a/maxf(absf(a.x)/bounds.x,absf(a.y)/bounds.y)
		var r := 12 if lock or goal else 6
		trace([pos-a*r+a.orthogonal()*r*0.65,pos,pos-a*r-a.orthogonal()*r*0.65],color,3 if goal or lock else 2)
		if goal or lock:
			label(("NAV   " if goal else "")+"%d m"%d,pos-a*(62 if goal else 46)+Vector2.DOWN*5,13,color,0.5)
		return
	if goal:
		var r := 16+sin(3*clock)*2
		trace([pos+Vector2.UP*r,pos+Vector2.RIGHT*r,pos+Vector2.DOWN*r,pos+Vector2.LEFT*r,pos+Vector2.UP*r],AMBER,2)
		var offset := Vector2.UP*26
		if not g.target.is_empty() and not g.cam.is_position_behind(g.target.node.position):
			var contact:Vector2 = g.cam.unproject_position(g.target.node.position)
			if contact.distance_squared_to(pos)<90.*90.:
				offset = Vector2(98 if pos.x<center.x else -98,-8)
				draw_line(pos+offset*.18,pos+offset*.55,AMBER,1.)
		label("NAV    %d m"%d,pos+offset,14,AMBER,0.5)
	elif lock:
		for i in 4:
			var a := Vector2.RIGHT.rotated(i*PI/2)
			var v := pos+(a+a.orthogonal())*21
			trace([v-a*12,v,v-a.orthogonal()*12],RED,2)
		g.barrier.draw(self,foe,pos,d)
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
	g.encounter.draw_raid(self)
	g.comms.draw(self)
	var zone:Rect2 = g.safe_rect() if g.mobile else Rect2(Vector2.ZERO,size)
	var center := Vector2(zone.end.x-125,zone.position.y+195) if g.mobile else Vector2(size.x-130,251)
	if g.mobile and zone.size.y<700: center.x -= 226
	g.radar.draw(self,center,76. if g.mobile else 82.)
	if not g.mobile:
		label("M   RADAR",Vector2(size.x-130,384),13,STEEL,.5)
		var power := Vector2(35,size.y-316)
		draw_rect(Rect2(power-Vector2(15,22),Vector2(240,90)),Color("03091796"))
		label("H   HYPER    /    "+g.drive.status(),power,15,AQUA)
		label("J   TRANSFER    /    %d EN"%g.reactor.energy,power+Vector2.DOWN*28,15,ICE)
		meter(power+Vector2.DOWN*42,206,6,g.reactor.energy*.01,AQUA,10)
	if g.mobile:
		mobile_instruments()
		return
	# Backplates keep fine text legible over bright planets and engine flares.
	var veil := Color("03091796")
	draw_rect(Rect2(c.x-108,size.y-189 if g.linked else size.y-161,216,61 if g.linked else 33),veil)
	draw_rect(Rect2(size.x-254,20,234,69),veil)
	var systems_y := size.y-(244 if not g.friends.is_empty() else 216)
	draw_rect(Rect2(20,systems_y,240,size.y-133-systems_y),veil)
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
		label(g.board.progress(g),Vector2(46,157),14,AQUA if g.contract_met() else STEEL)
	var freight:String = g.market.status(g)
	if freight!="": label(freight,Vector2(46,182),14,AMBER)
	var loadout = g.arsenal
	for i in 4:
		var o := Vector2(c.x-212+i*107,size.y-121)
		var active:bool = loadout.is_linked(i) if g.linked else loadout.index==i
		var color := AQUA if active else STEEL
		draw_rect(Rect2(o,Vector2(103,27)),INK)
		if active: draw_rect(Rect2(o,Vector2(103,27)),Color(AQUA,.16))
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
	if g.notice>0:
		var banner_pos := Vector2(c.x,142 if not e.boss.is_empty() else 83)
		var width := ui_font().get_string_size(g.lang.local(g.banner),HORIZONTAL_ALIGNMENT_LEFT,-1,18).x+36
		draw_rect(Rect2(banner_pos-Vector2(width*.5,24),Vector2(width,34)),veil)
		label(g.banner,banner_pos,18,AMBER,0.5)
	draw_rect(Rect2(29,28,3,51),AQUA)
	var chapter:String = ("ENDLESS") if g.endless else g.NAMES[g.sector]
	label(chapter,Vector2(46,45),16,AQUA)
	label(g.task(),Vector2(46,76),18)
	label("%07d"%g.points,Vector2(size.x-36,52),26,ICE,1)
	label("%d HOSTILES    /    %d FPS"%[g.foes.size(),Engine.get_frames_per_second()],Vector2(size.x-36,78),14,STEEL,1)
	var next_order:String = "INTERCEPT" if g.order else "FOCUS FIRE"
	var status:String = ("%.1f s"%g.order_cd) if g.order_cd>0 else next_order
	if not g.friends.is_empty():
		if g.active_order>0:
			status = ("FOCUS" if g.order else "INTERCEPT")+" %.1fs"%g.active_order
		label("Y    "+g.squadron.formation_name()+"   ×%d"%g.friends.size(),Vector2(35,size.y-223),14,STEEL)
		label("Z    "+status,Vector2(35,size.y-143),14,AMBER if g.active_order>0 else AQUA)
	if g.chain>1: label("CHAIN    ×%d"%g.chain,Vector2(size.x-35,114),18,AMBER,1)
	label("T    "+g.p.GRID[g.p.priority],Vector2(size.x-35,size.y-226),15,AQUA,1)
	if g.p.dash_cd>0: label("SIDE BURN    %.1fs"%g.p.dash_cd,Vector2(size.x-35,size.y-199),14,STEEL,1)
	if g.p.pivot_cd>0: label("FLIP    %.1f"%g.p.pivot_cd,Vector2(size.x-35,size.y-143),14,STEEL,1)
	var p := Vector2(35,size.y-108)
	label("HULL    %03d"%ceili(g.hp),p,18,RED if g.hp<30 else ICE)
	meter(p+Vector2(0,11),206,8,g.hp/g.career.HULL[g.career.frame],RED if g.hp<30 else ICE,10)
	meter(p+Vector2(0,26),206,5,g.shield/g.career.max_shield(),AQUA,6)
	label("SHIELD    %02d"%ceili(g.shield),p+Vector2.DOWN*56,14,AQUA)
	p.x = size.x-240
	label("OVERHEAT" if g.jammed else ("I    LINKED" if g.linked else g.arsenal.NAMES[g.arsenal.index]+"   /   LMB"),p,16,RED if g.jammed else ICE)
	meter(p+Vector2.DOWN*11,206,7,g.heat,RED if g.heat>0.8 else AMBER,16)
	var projected:float = loadout.preview_heat(g)
	if projected>g.heat:
		var x := minf(1.,projected)*204.
		draw_rect(Rect2(p+Vector2(x-1,8),Vector2(3,13)),RED if projected>=1. else ICE)
		if projected>=1.: label("JAM",p+Vector2.RIGHT*204,13,RED,1)
	if g.linked: label("ALT + 1–4    /    EDIT LINK",Vector2(c.x,size.y-173),13,AQUA,.5)
	meter(p+Vector2.DOWN*26,206,5,g.charge,AQUA)
	label("R    DISCHARGE    %d%%"%int(g.charge*100),p+Vector2.DOWN*56,14,AQUA)
	p = Vector2(c.x,size.y-49)
	label("%03d m/s"%g.p.v.length(),p,19,ICE,0.5)
	meter(p+Vector2(-88,13),176,5,g.p.reserve,RED if g.p.locked else AQUA,8)
	if g.p.coasting or g.p.boosting:
		label(inertia_label() if g.p.free_flight else ("DRIFT" if g.p.coasting else "BOOST"),p+Vector2.UP*28,14,AQUA,0.5)

func mobile_instruments():
	var bounds:Rect2 = g.safe_rect()
	var c := size*.5
	var a := bounds.position+Vector2(16,15)
	var b := Vector2(bounds.end.x-116,a.y)
	var e = g.encounter
	var height := 190 if g.market.aboard else (164 if g.contract and not g.endless else 122)
	draw_rect(Rect2(a,Vector2(375,height)),Color(INK,.78))
	draw_rect(Rect2(b-Vector2(252,0),Vector2(262,92 if g.career.carrier else 65)),Color(INK,.73))
	var objective:String = g.task().replace("F   HOME IN","GOAL")
	label(objective,a+Vector2(14,26),19,AQUA)
	label("HULL  %d      SHIELD  %d"%[ceili(g.hp),ceili(g.shield)],a+Vector2(14,55),17)
	meter(a+Vector2(14,67),168,7,g.hp/g.career.HULL[g.career.frame],RED if g.hp<30 else ICE,10)
	meter(a+Vector2(192,67),168,7,g.shield/g.career.max_shield(),AQUA,6)
	label(g.squadron.formation_name()+"  ×%d     /     %d m/s"%[g.friends.size(),g.p.v.length()],a+Vector2(14,103),17,STEEL)
	label("%07d"%g.points,b+Vector2.DOWN*26,23,ICE,1.)
	label("HAVEN   %d m    /    %d CR"%[g.p.position.distance_to(g.orbital.station.position),g.salvage*g.career.rate()],b+Vector2.DOWN*55,16,AMBER,1.)
	if g.career.carrier: label("AEGIS   "+("%.1fs"%g.orbital.refill if g.orbital.refill>0 else "READY"),b+Vector2.DOWN*82,16,AQUA,1.)
	if g.contract and not g.endless: label(g.board.progress(g),a+Vector2(4,150),16,STEEL)
	if g.market.aboard: label(g.market.status(g),a+Vector2(4,176),16,AMBER)
	if not e.boss.is_empty():
		label(e.boss.intent+"   /   PHASE %d"%e.phase,Vector2(c.x,40),19,RED,.5)
		meter(Vector2(c.x-155,55),310,8,float(e.boss.hp)/e.boss.max,RED,3)
		if e.warning!="": label(e.warning+"   %.1f"%e.warning_time,Vector2(c.x,90),17,AMBER,.5)
	if g.notice>0:
		var w := ui_font().get_string_size(g.lang.local(g.banner),HORIZONTAL_ALIGNMENT_LEFT,-1,17).x+24
		draw_rect(Rect2(c.x-w*.5,106,w,34),Color(INK,.8))
		label(g.banner,Vector2(c.x,130),17,AMBER,.5)
	draw_arc(c,28,0,TAU,44,AQUA if g.confirm>0 else FAINT,2,true)
	draw_circle(c,3,ICE)
	if not g.pad.expanded:
		var system_name:String = "LINKED" if g.linked else g.arsenal.NAMES[g.arsenal.index]
		var bottom := minf(bounds.end.y,size.y-70) if g.p.view_id==1 else bounds.end.y
		draw_rect(Rect2(c.x-151,bottom-65,302,36),Color(INK,.82))
		label(system_name+"    /    %d%% HEAT"%roundi(100*g.heat),Vector2(c.x,bottom-40),18,RED if g.jammed else ICE,.5)
		if g.p.free_flight: label(inertia_label(),Vector2(c.x,bottom-78),16,AMBER,.5)
		if g.salvo.scanning: g.salvo.draw(self)
	g.pad.draw(self,bounds)

func inertia_label()->String:
	if g.reactor.cold: return "COLD RUN"
	if g.reactor.settle>0: return "COOLING DOWN"
	return "ASSIST OFF"

func _draw():
	if not g or g.filming: return
	var overlay:bool = g.mobile and g.mode!="play"
	var safe:Rect2 = g.safe_rect() if overlay else Rect2()
	if overlay:
		draw_set_transform(safe.position,0.,(safe.size-Vector2.DOWN*g.menu_pad.BAR)/size)
	match g.mode:
		"title","pause": menu()
		"contracts": g.board.draw(self)
		"market": g.market.draw(self)
		"settings":
			g.settings.draw(self)
			if not g.mobile:
				var hint := "F3　English" if g.lang.japanese else "F3   日本語"
				var position_text := size*.5+Vector2(286,-119)
				draw_string(JP,position_text-Vector2(JP.get_string_size(hint,HORIZONTAL_ALIGNMENT_LEFT,-1,22).x*.5,0),hint,HORIZONTAL_ALIGNMENT_LEFT,-1,22,AQUA)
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
	if overlay:
		draw_set_transform(Vector2.ZERO)
		g.menu_pad.draw(self,safe)
	if g.save_error: label("SAVE FAILED",Vector2(size.x*.5,30),18,RED,.5)
	if g.result!="":
		draw_rect(Rect2(0,90,size.x,46),INK)
		label(g.result,Vector2(size.x/2,119),16,ICE,0.5)
