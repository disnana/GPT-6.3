extends RefCounted

const PAINT = [Color("68f4ee"),Color("ff9852"),Color("77aaff"),Color("cf94ff"),Color("ffca65")]
const CLASS = ["ALL-ROUND","RACER","ARMORED","DECEPTION","SOLAR"]

func stripe(h,p:Vector2,w:float,height:float,tint:Color,on:bool):
	h.draw_rect(Rect2(p,Vector2(w,height)),Color(tint,.155 if on else .045))
	if on: h.draw_rect(Rect2(p,Vector2(3,height)),tint)

func stats(c,i:int)->Array:
	return [c.HULL[i],c.SHIELD[i],c.SPEED[i],roundi(c.TURN[i]*100),roundi(c.IMPACT[i]*100)]

func yard(h):
	var c = h.g.career
	var i:int = c.preview
	var dye:Color = PAINT[i]
	var o := Vector2(55,h.size.y*.5-313)
	h.draw_texture_rect(h.shade,Rect2(Vector2.ZERO,h.size),false)
	h.draw_rect(Rect2(o-Vector2(26,12),Vector2(545,650)),Color("040c1aed"))
	h.draw_rect(Rect2(o-Vector2(26,12),Vector2(3,650)),dye)
	h.label("SHIPYARD",o+Vector2(0,35),32)
	h.label("%d CR"%c.cash,o+Vector2(490,35),24,h.AMBER,1)
	h.label("PILOT AIRFRAMES     /     EQUIPPED    "+c.FRAMES[c.frame],o+Vector2(0,65),14,h.STEEL)
	for j in 5:
		var p := o+Vector2(0,85+43*j)
		var owned:bool = bool(c.owned & (1<<j))
		var status := "EQUIPPED" if c.frame==j else ("OWNED" if owned else "%d CR"%c.COSTS[j])
		stripe(h,p,491,39,PAINT[j],i==j)
		h.label("%02d"%(j+1),p+Vector2(16,26),15,PAINT[j])
		h.label(c.FRAMES[j],p+Vector2(62,26),17,PAINT[j] if i==j else h.ICE)
		h.label(status,p+Vector2(474,26),15,h.AQUA if owned else h.AMBER,1)
	h.label("BASE PERFORMANCE",o+Vector2(0,329),14,h.STEEL)
	var values := stats(c,i)
	var current := stats(c,c.frame)
	if i!=c.frame: h.label("VS. "+c.FRAMES[c.frame],o+Vector2(490,329),14,h.STEEL,1)
	for j in 5:
		var p := o+Vector2(0,357+j*26)
		h.label(["Hull","Shield","Boost","Turn","Impact"][j],p,16)
		h.meter(p+Vector2(96,-10),228,7,float(values[j])/[160,90,307,128,123][j],dye,18)
		h.label(str(values[j])+["",""," m/s","%","%"][j],p+Vector2.RIGHT*420,15,h.ICE,1)
		var delta:int = values[j]-current[j]
		if delta:
			h.label("%+d"%delta,p+Vector2.RIGHT*490,15,h.AQUA if delta>0 else h.RED,1)
	h.label("U    "+c.SKILLS[i],o+Vector2(0,506),19,dye)
	h.label("%d s    COOLDOWN"%c.DELAY[i],o+Vector2(490,506),14,h.STEEL,1)
	h.label(c.EXPLAIN[i],o+Vector2(0,531),16)
	h.label(c.feedback,o+Vector2(0,570),16,h.AMBER)
	h.label("Tap a hull to preview. Confirm to buy or equip." if h.g.mobile else "UP / DOWN   Select     ENTER   Buy / equip     ESC   Back",o+Vector2(0,612),15,h.AQUA)
	var b := Vector2(h.size.x-49,o.y+597)
	h.label("SF–%02d     /     "%(i+1)+CLASS[i],b-Vector2.DOWN*30,15,dye,1)
	h.label(c.FRAMES[i],b,27,h.ICE,1)

func roster(h):
	var c = h.g.career
	var o := Vector2(h.size.x*.5-584,h.size.y*.5-310)
	var count:int = c.roster.size()
	var recruit:bool = c.member==count
	h.draw_rect(Rect2(Vector2.ZERO,h.size),Color("050d1b"))
	for j in 20:
		var a := o+Vector2(j*75-165,-100)
		h.draw_line(a,a+Vector2(-240,900),Color(h.STEEL,.035))
	h.label("WING COMMAND",o+Vector2(0,34),32)
	h.label("%d DEPLOYED    /    %d TOTAL"%[c.active_count(),count],o+Vector2(840,32),16,h.AQUA,1)
	h.label("%d CR"%c.cash,o+Vector2(1168,34),24,h.AMBER,1)
	h.draw_line(o+Vector2(0,58),o+Vector2(1168,58),h.FAINT)
	for j in 4:
		h.label(["UNIT","AIRFRAME","AI CHIP","STATUS"][j],o+Vector2([16,81,245,502][j],96),14,h.STEEL,1 if j==3 else 0)
	for j in range(c.offset,mini(count+1,c.offset+8)):
		var p := o+Vector2(0,112+(j-c.offset)*52)
		stripe(h,p,524,47,h.AQUA,c.member==j)
		if j==count:
			h.label("+      RECRUIT WINGMATE",p+Vector2(17,30),16,h.AMBER)
			continue
		var u:Dictionary = c.roster[j]
		h.label("%03d"%(j+1),p+Vector2(16,30),15,PAINT[u.frame])
		h.label(c.FRAMES[u.frame],p+Vector2(81,30),16,h.ICE)
		h.label(c.CHIPS[u.chip],p+Vector2(245,30),15,h.STEEL)
		h.label("ACTIVE" if u.active else "STANDBY",p+Vector2(502,30),14,h.AQUA if u.active else h.STEEL,1)
	if count>=8:
		var step := 410./(count+1)
		h.draw_rect(Rect2(o+Vector2(531,112+step*c.offset),Vector2(3,8*step)),h.AQUA)
	var q := o+Vector2(580,99)
	var k:int = c.choice
	var cost:int = c.wing_cost()
	var options:Array
	var description:String
	var installed := -1
	var action := "RECRUIT"
	if recruit:
		h.label("NEW WINGMATE",q,22,h.AMBER)
		options = c.FRAMES
		h.label("Select an independent hull for a new pilot.",q+Vector2(0,48),17)
		h.label("Starts deployed with a Wing chip and stock systems.",q+Vector2(0,82),16,h.STEEL)
		h.label("Recruitment does not unlock the player airframe.",q+Vector2(0,116),16,h.STEEL)
		description = "%d HULL    /    %d SHIELD    /    %d m/s BOOST"%[c.HULL[k],c.SHIELD[k],c.SPEED[k]]
	else:
		var u:Dictionary = c.roster[c.member]
		h.label("UNIT %03d     /     "%(c.member+1)+c.FRAMES[u.frame],q,22,PAINT[u.frame])
		var current := [c.CHIPS[u.chip],c.PARTS[u.part],"DEPLOYED" if u.active else "STANDBY"]
		for j in 3:
			var p := q+Vector2(0,26+j*43)
			stripe(h,p,588,39,h.AQUA,c.row==j)
			h.label(["AI CHIP","PART","DEPLOYMENT"][j],p+Vector2(14,26),15,h.AQUA if c.row==j else h.STEEL)
			h.label(current[j],p+Vector2(570,26),16,h.ICE,1)
		options = [c.CHIPS,c.PARTS,["STANDBY","DEPLOYED"]][c.row]
		installed = [u.chip,u.part,int(u.active)][c.row]
		if c.row==2:
			k = 1-int(u.active)
			description = "Join the next sortie." if k else "Remain in reserve."
			action = "TOGGLE"
		else:
			description = c.CHIP_DESC[k] if c.row==0 else c.PART_DESC[k]
			action = "INSTALLED" if installed==k else ("BUY + EQUIP" if cost else "EQUIP")
	h.label("PREVIEW",q+Vector2(0,201),14,h.STEEL)
	h.label("%02d   /   %02d"%[k+1,options.size()],q+Vector2(588,201),14,h.STEEL,1)
	h.label("<     "+options[k]+"     >",q+Vector2(294,253),26,h.AQUA,.5)
	h.label(description,q+Vector2(294,292),17,h.ICE,.5)
	stripe(h,q+Vector2(0,339),588,52,h.AMBER,true)
	h.label(action if h.g.mobile else "ENTER     /     "+action,q+Vector2(16,372),16,h.AMBER)
	h.label("%d CR"%cost,q+Vector2(570,372),18,h.RED if cost>c.cash else h.ICE,1)
	h.label(c.feedback,q+Vector2(0,430),17,h.AMBER)
	h.draw_line(o+Vector2(0,563),o+Vector2(1168,563),h.FAINT)
	if not h.g.mobile: h.label("A   All      S   Standby      D   First two",o+Vector2(0,550),14,h.STEEL)
	h.label("Swipe to scroll. Tap a unit, then a category. Confirm to apply." if h.g.mobile else "UP / DOWN    Unit          N    Recruit          TAB    Category          LEFT / RIGHT    Option          ENTER    Confirm          ESC    Back",o+Vector2(584,606),16,h.AQUA,.5)
