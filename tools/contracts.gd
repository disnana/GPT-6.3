extends SceneTree

const Career = preload("res://career.gd")
const Board = preload("res://contracts.gd")
var errors := 0

func verify(ok:bool,what:String):
	if ok: return
	push_error(what)
	errors += 1

func _initialize():
	# Quote and actual settlement must agree across modes, ranks and repeats.
	for level in 5:
		for sector in 3:
			for hunt in [false,true]:
				for id in 6:
					var c = Career.new()
					c.level = level
					c.reputation = 2500
					c.deal = id
					for attempt in 2:
						c.begin()
						var forecast:int = c.quote(id,sector,hunt)
						var before:int = c.cash
						c.award(sector,0,10,true,0,hunt)
						c.pay_deal(id)
						verify(c.pay_deal(id)==0,"duplicate premium")
						verify(c.cash-before==forecast and c.earned==forecast,"forecast mismatch")
						verify(c.fulfilled[id]==(attempt+1 if id else 0),"client history")
	var c = Career.new()
	c.level = 0
	c.award(0,3,0,true)
	verify(c.pay_deal(5)==0,"locked express payment")
	verify(c.pay_deal(1)==102 and c.cash==508,"rounding and bounty")
	verify(c.reputation==95,"contract reputation")
	c.begin()
	c.award(0,2,0,false)
	verify(c.pay_deal(1)==0,"loss premium")
	c.begin()
	c.award(0,2,0,true,1)
	verify(c.pay_deal(1)==0,"endless premium")
	c.award(0,3,0,false,2)
	verify(c.pay_deal(1)==0,"endless loss")
	var cfg := ConfigFile.new()
	c.deal = 1
	c.write(cfg)
	var restored = Career.new()
	restored.read(cfg)
	verify(restored.deal==1 and restored.fulfilled[1]==1,"order persistence")
	for invalid in [-1,4,5,6]:
		cfg.set_value("contracts","active",invalid)
		restored.read(cfg)
		verify(restored.deal==0,"locked or invalid order")
	restored.read(ConfigFile.new())
	verify(restored.deal==0 and restored.fulfilled[1]==0,"legacy save defaults")
	var board = Board.new()
	board.cursor = 4
	verify(board.guidance(c).contains("LICENSE D"),"license gate")
	c.reputation = 260
	verify(board.guidance(c).contains("Stand down"),"conflicting deployment")
	for unit in c.roster: unit.active = false
	verify(board.guidance(c)=="","solo eligible")
	if not errors: print("STARFALL_CONTRACTS_PASS")
	quit(1 if errors else 0)
