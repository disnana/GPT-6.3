extends Control

const GOLD = Color("ffda91")
const PALE = Color("fff8e5")
const MIST = Color("bfd2dc")
const INK = Color("09121fed")
const BLOOD = Color("ff675f")
const GLYPH = [Color("ff955c"),Color("77ecff"),Color("cb96ff")]
var g
var roman := SystemFont.new()
var veil := GradientTexture1D.new()
var t := 0.0

func _ready():
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	roman.font_names = PackedStringArray(["Times New Roman","Liberation Serif","DejaVu Serif"])
	veil.gradient = Gradient.new()
	veil.gradient.offsets = PackedFloat32Array([0,0.29,0.58,1])
	veil.gradient.colors = PackedColorArray([Color("050c17ff"),Color("081021eb"),Color("08102124"),Color("08102104")])

func _process(dt):
	t += dt
	queue_redraw()

func txt(s:String,x:float,y:float,n:int=18,c:Color=PALE,align:float=0.0,serif:=false):
	var f:Font = roman if serif else ThemeDB.fallback_font
	var p := Vector2(x-f.get_string_size(s,HORIZONTAL_ALIGNMENT_LEFT,-1,n).x*align,y).round()
	draw_string_outline(f,p,s,HORIZONTAL_ALIGNMENT_LEFT,-1,n,4,Color(0.02,0.03,0.05,0.56*c.a))
	draw_string(f,p,s,HORIZONTAL_ALIGNMENT_LEFT,-1,n,c)

func diamond(p:Vector2,r:float,c:Color,fill:=false):
	var points := PackedVector2Array([p+Vector2.UP*r,p+Vector2.RIGHT*r,p+Vector2.DOWN*r,p+Vector2.LEFT*r,p+Vector2.UP*r])
	if fill: draw_colored_polygon(points,c)
	else: draw_polyline(points,c,1.6,true)

func rule(x:float,y:float,w:float):
	draw_line(Vector2(x,y),Vector2(x+w,y),Color(GOLD,0.55),1.2)
	diamond(Vector2(x+w,y),4,GOLD,true)

func bar(x:float,y:float,w:float,fraction:float,c:Color,h:=6.0):
	draw_rect(Rect2(x-2,y-2,w+4,h+4),INK)
	draw_rect(Rect2(x,y,w*clampf(fraction,0,1),h),c)

func emblem(p:Vector2,r:float,c:Color):
	draw_arc(p,r,0,TAU,64,c,1.4,true)
	diamond(p,r*1.3,c)
	diamond(p,r*0.39,c,true)
	for i in 8:
		var a := Vector2.RIGHT.rotated(i*PI/4)
		draw_line(p+a*r*0.56,p+a*r*0.88,c,1.4,true)

func menu():
	draw_texture_rect(veil,Rect2(Vector2.ZERO,size),false)
	var y := size.y*0.5
	emblem(Vector2(110,y-337),22,GOLD)
	txt("T H E    S U N K E N    C H O I R",160,y-330,18,GOLD)
	txt("VESPER",78,y-195,126,PALE,0,true)
	rule(88,y-158,466)
	var pause:bool = g.mode=="pause"
	txt("Intermission" if pause else "Break the choir. Silence its conductor.",88,y-109,25,PALE,0,true)
	draw_rect(Rect2(88,y-67,450,58),Color(GOLD,0.13+0.03*sin(3*t)))
	draw_rect(Rect2(88,y-67,3,58),GOLD)
	txt("ESC" if pause else "ENTER",109,y-30,18,GOLD)
	txt("Resume" if pause else "Begin campaign",233,y-30,22)
	txt("R    Restart      Q    Title" if pause else "E    Endless mode",109,y+34,19,MIST)
	txt("WASD   Move      C   Slide      SPACE   Jump / hold to rise",88,y+107,17)
	txt("LMB   Cast      1 / 2 / 3   Switch spell      SHIFT   Dash",88,y+138,17)
	txt("Mix spells on one target. Shoot through your dash trail.",88,y+176,17,GOLD)
	rule(88,y+216,466)
	txt("G   Render %d%%       V   Motion %s       M   Audio %d%%"%[[65,82,100][g.quality],"on" if g.motion else "off",roundi(g.volume*100)],88,y+260,16,MIST)
	txt("− / +   Aim %.2f       F11   Fullscreen       F12   Photo"%(g.sense*1000),88,y+292,16,MIST)
	txt("BEST    %06d"%g.best,88,y+368,17,GOLD)
	if not pause:
		txt("ESC    Quit",550,y+368,16,MIST,1)
		draw_rect(Rect2(size.x-437,52,391,95),Color("081021de"))
		txt("TAB    /    "+g.ORDERS[g.order],size.x-409,91,20,GOLD)
		txt(g.TRAITS[g.order],size.x-409,124,16,PALE)

func interlude():
	var x := size.x*0.5
	var y := size.y*0.5
	draw_rect(Rect2(Vector2.ZERO,size),Color("051122d5"))
	emblem(Vector2(x,y-225),38,GOLD)
	txt("M O V E M E N T    %02d     /     %06d  PTS"%[g.wave+1,g.score],x,y-128,18,GOLD,0.5)
	if g.mode=="choice":
		txt("Choose a blessing",x,y-43,64,PALE,0.5,true)
		txt("All blessings restore 40 health.",x,y+6,19,MIST,0.5)
		for i in 3:
			var u := x+330*(i-1)
			draw_rect(Rect2(u-151,y+64,302,194),INK)
			rule(u-151,y+64,302)
			diamond(Vector2(u,y+104),23,GOLD)
			txt(str(i+1),u,y+110,18,GOLD,0.5)
			txt(["Wrath","Zephyr","Resolve"][i],u,y+176,35,PALE,0.5,true)
			txt(["+24% base damage","+0.32 dash charges / s","+35 max health"][i],u,y+222,17,MIST,0.5)
	else:
		txt("The choir falls silent" if g.mode=="win" else "The choir endures",x,y-22,76,PALE,0.5,true)
		txt("TIME   %02d:%02d        BEST   %06d"%[int(g.elapsed/60),int(g.elapsed)%60,g.best],x,y+56,20,GOLD,0.5)
		txt("R    Play again           ESC    Title",x,y+177,23,PALE,0.5)

func marker(p:Vector3,foe=null):
	var center := size*0.5
	var behind:bool = g.cam.is_position_behind(p)
	var pos:Vector2 = g.cam.unproject_position(p)
	var goal := foe==null
	var col := GOLD if goal else BLOOD
	if behind or not Rect2(Vector2(18,33),size-Vector2(36,66)).has_point(pos):
		var q:Vector3 = g.cam.to_local(p)
		var a := Vector2(q.x,-q.y)
		if behind: a.y += absf(q.z)
		if a.is_zero_approx(): a=Vector2.DOWN
		a = a.normalized()
		var tip := center+a*size*0.39
		var w := 13 if goal else 8
		draw_colored_polygon(PackedVector2Array([tip,tip-a*w*1.6+a.orthogonal()*w,tip-a*w*1.6-a.orthogonal()*w]),col)
		pos = tip-a*35
	elif not goal:
		var width := 100 if foe.kind==3 else 48
		bar(pos.x-width/2.0,pos.y,width,foe.hp/foe.max,col,4)
		if foe.mark>=0: diamond(pos+Vector2.UP*11,6,GLYPH[foe.mark],true)
		return
	else:
		pos.y -= 44
		diamond(pos,11,GOLD)
		diamond(pos,5,GOLD,true)
	if goal:
		txt(("BELL" if g.wave==2 else "GATE")+"  %d m"%g.cam.global_position.distance_to(p),pos.x,pos.y-18,17,GOLD,0.5)

func play():
	var x := size.x
	var y := size.y
	var center := size*0.5
	var c:Color = GLYPH[g.kind]
	if g.hurt>0:
		draw_rect(Rect2(Vector2.ZERO,size),Color(BLOOD,minf(0.22,g.hurt)))
	for f in g.foes:
		marker(f.node.position+Vector3.UP*(3.1 if f.kind==3 else 1.42),f)
	if is_instance_valid(g.gate): marker(g.gate.position)
	draw_rect(Rect2(36,34,372,99),Color("09121fbf"))
	draw_rect(Rect2(36,34,3,99),GOLD)
	var chapter:String = g.TITLES[g.wave] if g.wave<5 else "ENDLESS"
	txt("%02d    /    "%(g.wave+1)+chapter,58,71,20,GOLD)
	var task := "Defeat the choir"
	if g.wave==1 and g.ring<5: task = "Fly through gates   %d / 5"%g.ring
	if g.wave==2: task = "Guard bell   %d%%"%ceili(g.bell)
	if g.wave==3 and g.reactions<3: task = "Mix elements   %d / 3"%g.reactions
	txt(task,58,110,18)
	txt("%d left"%g.foes.size(),385,110,17,MIST,1)
	txt("%06d"%g.score,x-50,75,38,PALE,1,true)
	txt("%02d:%02d   /   %d FPS"%[int(g.elapsed/60),int(g.elapsed)%60,Engine.get_frames_per_second()],x-50,105,16,MIST,1)
	if g.chain>1:
		txt("CHAIN   ×%d"%g.chain,x-50,151,24,GOLD,1)
		bar(x-168,161,118,g.chain_time/3,GOLD,3)
	draw_circle(center,4,INK)
	draw_circle(center,2.4,PALE)
	for i in 4:
		var d := Vector2.RIGHT.rotated(PI*0.5*i)
		draw_line(center+d*9,center+d*15,PALE,2,true)
		if g.hit>0:
			d = d.rotated(PI/4)
			draw_line(center+d*13,center+d*23,GOLD,3,true)
	if g.notice>0: txt(g.message,center.x,center.y+90,23,GOLD,0.5)
	txt("%d"%ceili(g.hp),56,y-99,36)
	txt("/ %d    VITALITY"%g.maxhp,144,y-100,16,MIST)
	bar(58,y-82,272,g.hp/g.maxhp,BLOOD if g.hp<30 else GOLD,10)
	bar(58,y-63,272,g.player.mana,GLYPH[1],4)
	txt("HOVER",58,y-35,14,MIST)
	txt("%02d m/s"%g.player.speed,center.x,y-86,17,PALE,0.5)
	for i in 2: bar(center.x-89+i*92,y-70,86,g.player.charge-i,GOLD,6)
	txt("DASH    /    SHIFT",center.x,y-35,14,MIST,0.5)
	for i in 3:
		var p := Vector2(x-311+105*i,y-93)
		draw_circle(p,27,INK)
		if i==g.kind: emblem(p,24,c)
		else: diamond(p,20,GLYPH[i])
		draw_circle(p,11,INK)
		txt(str(i+1),p.x,p.y+6,17,GLYPH[i],0.5)
		txt(g.SPELLS[i],p.x,y-37,16,GLYPH[i] if i==g.kind else MIST,0.5)
	if not g.lines.is_empty():
		txt("Q    RECALL    %.1f"%g.lines.back().life,center.x,y-122,18,GOLD,0.5)
	if g.clock<6:
		var tips := ["Switch spells between hits to trigger a reaction.","Aim up and dash through the gold rings.","Intercept the choir before the bell breaks.","Hit one enemy with two different spells.","Shoot your dash trail to detonate it."]
		txt(tips[mini(g.wave,4)],center.x,85,19,PALE,0.5)

func _draw():
	if not g or g.filming: return
	match g.mode:
		"title","pause": menu()
		"play": play()
		_: interlude()
	if g.result!="":
		draw_rect(Rect2(0,175,size.x,62),INK)
		txt(g.result,size.x/2,215,18,GOLD,0.5)
