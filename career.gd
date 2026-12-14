extends RefCounted
## Persistent progression. One settlement per stage, or per completed survival wave.
const LEVELS = ["CADET","PILOT","VETERAN","ACE","ECLIPSE"]
const MULT = [1.,1.3,1.7,2.25,3.]
const BONUS = [150,230,330,470,700]
const TITLES = ["ORBITAL","VANGUARD","SENTINEL","SKYBREAKER","ECLIPSE LORD"]
const INFO = ["Slow pursuit, little lead","Lead and break away","Flankers and evasive turns","Crossfire and retreat","Squad coordination and heat punish"]
const GEAR = ["FLUX ARRAY","HEAT SINK","AEGIS","VECTOR DRIVE","WING LINK","SERAPH CORE"]
const DETAILS = ["+12% impact per rank","Cooling +20% per rank","Shield +15 per rank","Boost recharge +25% per rank","Wing damage +35% per rank","Gold wings, +25% impact, B ascension"]
const PRICE = [180,150,170,140,130,1800]
const GRADES = ["F","E","D","C","B","A","S"]
const THRESHOLDS = [0,100,260,520,950,1550,2400]
const MISSION_PAY = [220,300,380]
const HUNT_PAY = [350,490,650]
const DEAL_PERCENT = [0,40,60,30,85,100]
const DEAL_GRADE = [0,0,0,0,2,4]
const DEAL_REP = 25
const CLIENT_TIERS = ["FREELANCE","REGULAR","TRUSTED","PARTNER"]
const CLIENT_TARGETS = [0,3,7,12]
const CLIENT_POINTS = [0,5,10,15]
var deal := 0
var fulfilled := [0,0,0,0,0,0]
var reputation := 0
var carrier := false
var cash := 0

func grade()->int:
	for i in range(6,0,-1):
		if reputation>=THRESHOLDS[i]: return i
	return 0

func rate()->int:
	return 10+grade()

func standing()->String:
	var i := grade()
	return "LICENSE "+GRADES[i]+"    /    "+str(reputation)+(" / %d"%THRESHOLDS[i+1] if i<6 else "")+" REP"

var level := 1
var ranks := [0,0,0,0,0,0]
var medals := [0,0,0,0,0]
var records := [0,0,0,0,0]
var selected := 0
var last := {}
var settled := false
var wave_kills := 0
var earned := 0
var feedback := ""

func read(cfg:ConfigFile):
	load_fleet(cfg)
	reputation = maxi(0,int(cfg.get_value("career","rep",0)))
	deal = int(cfg.get_value("contracts","active",0))
	if not unlocked(deal): deal = 0
	for i in range(1,fulfilled.size()):
		fulfilled[i] = maxi(0,int(cfg.get_value("contracts",str(i),0)))
	carrier = cfg.get_value("career","carrier",false)==true
	cash = maxi(0,int(cfg.get_value("career","credits",0)))
	level = clampi(int(cfg.get_value("career","difficulty",1)),0,4)
	for i in ranks.size():
		ranks[i] = clampi(int(cfg.get_value("gear",GEAR[i],0)),0,limit(i))
	for i in 5:
		medals[i] = int(cfg.get_value("clears",LEVELS[i],0)) & 7
		records[i] = maxi(0,int(cfg.get_value("records",LEVELS[i],0)))

func write(cfg:ConfigFile):
	save_fleet(cfg)
	cfg.set_value("contracts","active",deal)
	for i in range(1,fulfilled.size()):
		cfg.set_value("contracts",str(i),fulfilled[i])
	cfg.set_value("career","rep",reputation)
	cfg.set_value("career","carrier",carrier)
	cfg.set_value("career","credits",cash)
	cfg.set_value("career","difficulty",level)
	for i in ranks.size(): cfg.set_value("gear",GEAR[i],ranks[i])
	for i in 5:
		cfg.set_value("clears",LEVELS[i],medals[i])
		cfg.set_value("records",LEVELS[i],records[i])

func title()->String:
	for i in range(4,-1,-1):
		if medals[i]==7: return TITLES[i]
	return "RECRUIT"

func cleared()->int:
	var mask := 0
	for m in medals: mask |= m
	return int(bool(mask&1))+int(bool(mask&2))+int(bool(mask&4))

func limit(i:int)->int: return 1 if i==5 else 3
func cost(i:int)->int: return PRICE[i]*(1+int(ranks[i]))
func max_shield()->float: return SHIELD[frame]+15.*ranks[2]+20.*temp[1]
func power()->float: return IMPACT[frame]*(1.+.15*temp[0])*(1.+.12*ranks[0])*(1.25 if ranks[5] else 1.)

func buy()->bool:
	var i := selected
	if ranks[i]>=limit(i):
		feedback = "ALREADY AT MAXIMUM"
		return false
	if i==5 and cleared()<3:
		feedback = "CLEAR EACH SECTOR ON ANY DIFFICULTY"
		return false
	if cash<cost(i):
		feedback = "NEED %d MORE CR"%(cost(i)-cash)
		return false
	cash -= cost(i)
	ranks[i] += 1
	feedback = GEAR[i]+"    /    INSTALLED"
	return true

func unlocked(id:int)->bool:
	return id>=0 and id<DEAL_GRADE.size() and grade()>=DEAL_GRADE[id]

func first_bonus(sector:int,hunt:bool)->int:
	var history:int = trophies[level] if hunt else medals[level]
	return 0 if history & (1<<sector) else BONUS[level]+(100 if hunt else 0)

# Relationships are independent. Switching clients keeps progress, never stacks rates.
func client_tier(id:int)->int:
	if id:
		for i in range(CLIENT_TARGETS.size()-1,0,-1):
			if fulfilled[id]>=CLIENT_TARGETS[i]: return i
	return 0

func deal_percent(id:int)->int:
	return DEAL_PERCENT[id]+CLIENT_POINTS[client_tier(id)]

func premium(id:int,pay:int)->int:
	return roundi(pay*deal_percent(id)/100.)

# A successful sortie with no kills or salvage, including any first-clear bonus.
func quote(id:int,sector:int,hunt:bool)->int:
	var base := roundi((HUNT_PAY if hunt else MISSION_PAY)[sector]*MULT[level])
	return base+first_bonus(sector,hunt)+premium(id,base)

# Caller checks the flight objective. Only the first settlement may add a premium.
func pay_deal(id:int)->int:
	if not settled or id==0 or not unlocked(id) or last.has("deal"): return 0
	if last.wave!=0 or last.base<=0: return 0
	var bonus := premium(id,last.amount-last.extra)
	last.deal = bonus
	last.rep += DEAL_REP
	reputation += DEAL_REP
	cash += bonus
	earned += bonus
	# Pay at the quoted rate. Crossing a threshold affects subsequent orders only.
	var tier := client_tier(id)
	fulfilled[id] += 1
	if client_tier(id)>tier:
		last.client_upgrade = "%s   /   NEXT +%d%%"%[CLIENT_TIERS[tier+1],deal_percent(id)]
	return bonus

func begin():
	settled = false
	earned = 0
	wave_kills = 0
	last = {}

func award(sector:int,kills:int,points:int,won:bool,wave:int=0,hunt:bool=false)->int:
	if settled: return 0
	var survival := wave>0
	if survival and won and last.get("wave",0)>=wave: return 0
	var defeated := maxi(0,kills-wave_kills)
	var base := 0
	var extra := 0
	if survival:
		if won: base = 70+mini(20,wave)*10
	elif won:
		base = (HUNT_PAY if hunt else MISSION_PAY)[sector]
		extra = first_bonus(sector,hunt)
		if hunt: trophies[level] |= 1<<sector
		else: medals[level] |= 1<<sector
	var bounty := mini(defeated,20)*(12 if won else 4)
	var amount := roundi((base+bounty)*MULT[level])+extra
	cash += amount
	earned += amount
	records[level] = maxi(points,records[level])
	last = {"base":base,"bounty":bounty,"extra":extra,"amount":amount,"wave":wave}
	var rep := 0
	if won:
		rep = roundi((20 if survival else (120 if hunt else 70))*MULT[level])
		reputation += rep
	last.rep = rep
	wave_kills = kills
	settled = not survival or not won
	return amount

# Airframes are blueprints for the player. Each AI wingmate owns a separate hull.
const FRAMES = ["SLIPSTREAM","SWIFT","BASTION","MIRAGE","HELIOS"]
const COSTS = [0,520,780,1050,1600]
const HULL = [100,76,160,85,110]
const SHIELD = [60,42,90,54,50]
const SPEED = [229,307,175,246,215]
const TURN = [1.,1.28,.73,1.14,.91]
const IMPACT = [1.,.90,1.05,.96,1.23]
const SKILLS = ["REBOOT","PHASE DASH","AEGIS DOME","ECHO DECOY","SOLAR FLARE"]
const EXPLAIN = ["Vent heat and refill boost instantly.","Surge forward and evade for 1 second.","Block damage to you and the convoy for 5 seconds.","Draw pursuit to a decoy for 6 seconds.","Burn hostiles within 320 m for 4 seconds."]
const DELAY = [12.,8.,19.,16.,18.]
const CHIPS = ["WING","HUNTER","GUARD","MEDIC","SALVAGER"]
const CHIP_DESC = ["Stay in formation and provide covering fire.","Flank the marked enemy at close range.","Intercept incoming fire near allies.","Restore hull and repair the transport.","Recycle energy to cool and charge the player."]
const CHIP_COST = [0,200,220,280,240]
const PARTS = ["STOCK","TURBO","AMPLIFIER","RELAY"]
const PART_COST = [0,140,220,180]
const PART_DESC = ["Standard flight systems","Higher flight speed","Stronger role effects","Shorter action intervals"]
var owned := 1
var frame := 0
var roster:Array = []
var trophies := [0,0,0,0,0]
var preview := 0
var member := 0
var row := 0
var choice := 0
var offset := 0
var temp := [0,0,0]

func _init():
	for i in 2: roster.append(wing(0))

func wing(model:int)->Dictionary:
	return {"frame":model,"chip":0,"part":0,"chips":1,"parts":1,"active":true}

func load_fleet(cfg:ConfigFile):
	owned = (int(cfg.get_value("fleet","owned",1)) & 31) | 1
	frame = clampi(int(cfg.get_value("fleet","frame",0)),0,4)
	if not (owned & (1<<frame)): frame = 0
	for i in 5: trophies[i] = int(cfg.get_value("hunt",LEVELS[i],0)) & 7
	var data = cfg.get_value("fleet","wing",[])
	if data is Array and data.size()>=2:
		var restored := []
		for item in data:
			if not item is Dictionary: continue
			var unit := wing(clampi(int(item.get("frame",0)),0,4))
			for k in ["chip","part"]:
				var mask:int = 31 if k=="chip" else 15
				unit[k+"s"] = 1 | (int(item.get(k+"s",1)) & mask)
				var idx:int = clampi(int(item.get(k,0)),0,4 if k=="chip" else 3)
				if unit[k+"s"] & (1<<idx): unit[k] = idx
			unit.active = bool(item.get("active",true))
			restored.append(unit)
		if restored.size()>=2: roster = restored

func save_fleet(cfg:ConfigFile):
	cfg.set_value("fleet","owned",owned)
	cfg.set_value("fleet","frame",frame)
	cfg.set_value("fleet","wing",roster)
	for i in 5: cfg.set_value("hunt",LEVELS[i],trophies[i])

func equip()->bool:
	if not (owned & (1<<preview)):
		if not spend(COSTS[preview]): return false
		owned |= 1<<preview
	frame = preview
	feedback = FRAMES[frame]+"   /   READY"
	return true

func spend(amount:int)->bool:
	if amount<0: return false
	if cash<amount:
		feedback = "NEED %d MORE CR"%(amount-cash)
		return false
	cash -= amount
	return true

func active_count()->int:
	var count := 0
	for unit in roster:
		if unit.active: count += 1
	return count

func select_member(idx:int):
	member = posmod(idx,roster.size()+1)
	row = 0
	choice = 0 if member==roster.size() else roster[member].chip
	offset = clampi(offset, maxi(0,member-7),member)
	feedback = ""

func wing_cost()->int:
	if member==roster.size(): return 320+roundi(.5*COSTS[choice])
	var u:Dictionary = roster[member]
	if row==0: return 0 if u.chips&(1<<choice) else CHIP_COST[choice]
	if row==1: return 0 if u.parts&(1<<choice) else PART_COST[choice]
	return 0

func outfit()->bool:
	if not spend(wing_cost()): return false
	if member==roster.size():
		roster.append(wing(choice))
		select_member(member)
		feedback = "WINGMATE %03d   /   ONLINE"%(member+1)
		return true
	var u:Dictionary = roster[member]
	if row==2:
		u.active = not u.active
		feedback = "DEPLOYED" if u.active else "STANDBY"
	else:
		var key := "chip" if row==0 else "part"
		u[key+"s"] |= 1<<choice
		u[key] = choice
		feedback = "INSTALLED"
	return true
