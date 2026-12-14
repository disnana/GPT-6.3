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
var cash := 0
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
	cash = maxi(0,int(cfg.get_value("career","credits",0)))
	level = clampi(int(cfg.get_value("career","difficulty",1)),0,4)
	for i in ranks.size():
		ranks[i] = clampi(int(cfg.get_value("gear",GEAR[i],0)),0,limit(i))
	for i in 5:
		medals[i] = int(cfg.get_value("clears",LEVELS[i],0)) & 7
		records[i] = maxi(0,int(cfg.get_value("records",LEVELS[i],0)))

func write(cfg:ConfigFile):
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
func max_shield()->float: return 60.+15.*ranks[2]
func power()->float: return (1.+.12*ranks[0])*(1.25 if ranks[5] else 1.)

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

func begin():
	settled = false
	earned = 0
	wave_kills = 0
	last = {}

func award(sector:int,kills:int,points:int,won:bool,wave:int=0)->int:
	if settled: return 0
	var survival := wave>0
	if survival and won and last.get("wave",0)>=wave: return 0
	var defeated := maxi(0,kills-wave_kills)
	var base := 0
	var extra := 0
	if survival:
		if won: base = 70+mini(20,wave)*10
	elif won:
		base = [220,300,380][sector]
		if not (medals[level] & (1<<sector)):
			extra = BONUS[level]
			medals[level] |= 1<<sector
	var bounty := mini(defeated,20)*(12 if won else 4)
	var amount := roundi((base+bounty)*MULT[level])+extra
	cash += amount
	earned += amount
	records[level] = maxi(points,records[level])
	last = {"base":base,"bounty":bounty,"extra":extra,"amount":amount,"wave":wave}
	wave_kills = kills
	settled = not survival or not won
	return amount
