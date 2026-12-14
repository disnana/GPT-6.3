extends CharacterBody3D

var cam := Camera3D.new()
var hands = preload("res://hands.gd").new()
var grace := 0.0
var buffer := 0.0
var charge := 2.0
var slide := 0.0
var slide_lock := 0.0
var dash := 0.0
var departure: Vector3
var start: Vector3
var thrust: Vector3
var mana := 1.0
var kick := 0.0
var lean := 0.0
var speed := 0.0
var game

func _ready():
	game = get_parent()
	var shape := CollisionShape3D.new()
	shape.shape = CapsuleShape3D.new()
	shape.shape.radius = 0.38
	shape.shape.height = 1.7
	shape.position.y = 0.85
	add_child(shape)
	floor_snap_length = 0.48
	floor_max_angle = 0.95
	add_child(cam)
	cam.near = 0.035
	cam.far = 1800
	cam.add_child(hands)
	reset()

func reset():
	thrust = Vector3.ZERO
	position = Vector3(0,0.1,11)
	rotation = Vector3.ZERO
	cam.rotation = Vector3(-0.02,0,0)
	cam.position.y = 1.56
	cam.fov = 80
	velocity = Vector3.ZERO
	charge = 2
	mana = 1
	slide = 0
	dash = 0
	grace = 0
	buffer = 0
	slide_lock = 0
	speed = 0
	kick = 0
	lean = 0

func blink():
	if charge < 1 or dash > 0: return
	charge -= 1
	departure = position
	start = cam.global_position
	thrust = -cam.global_basis.z * 52
	dash = 0.23
	game.sound.play("dash")

func skid():
	if slide_lock <= 0 and is_on_floor():
		slide = 0.78
		slide_lock = 1.08
		var dir := Vector3(velocity.x,0,velocity.z)
		if dir.length() < 2: dir = -basis.z
		velocity = dir.normalized()*clampf(speed+7,16,30)
		game.sound.play("slide")

func step(dt:float, move:Vector2, hover:bool):
	var grounded := is_on_floor()
	grace = 0.105 if grounded else grace-dt
	charge = minf(2,charge+dt*game.recharge)
	buffer -= dt
	slide -= dt
	slide_lock -= dt
	var wish := basis * Vector3(move.x,0,move.y).limit_length()
	var h := Vector3(velocity.x,0,velocity.z)
	if dash>0:
		velocity = thrust
		dash -= dt
	else:
		if slide>0:
			h = (h+wish*dt*12).limit_length(h.length()).move_toward(Vector3.ZERO,dt*4)
			h += Vector3(get_floor_normal().x,0,get_floor_normal().z)*dt*30
		elif grounded:
			h = h.move_toward(wish*10.6,dt*55)
		else:
			h = (h+wish*dt*24).limit_length(maxf(11,h.length()-dt*1.6))
		velocity.x = h.x
		velocity.z = h.z
		velocity.y -= dt*27
		if grace>0 and buffer>0:
			velocity.y = 10 if slide<=0 else 11.7
			h *= 1.1
			velocity.x = h.x
			velocity.z = h.z
			grace = 0
			buffer = 0
			slide = 0
			game.sound.play("jump")
		elif grounded:
			mana = minf(1,mana+dt*1.45)
		elif hover and mana>0 and velocity.y<5:
			mana -= dt*0.65
			velocity.y = move_toward(velocity.y,5,dt*48)
	move_and_slide()
	if dash<=0 and thrust != Vector3.ZERO:
		game.echo(start,cam.global_position)
		thrust = Vector3.ZERO
		velocity = velocity.limit_length(19)
	if Vector2(position.x,position.z).length()>46:
		var n := Vector3(position.x,0,position.z).normalized()
		position = n*45.9+Vector3.UP*position.y
		velocity -= n*maxf(0,velocity.dot(n))
	if position.y>22:
		position.y = 22
		velocity.y = minf(0,velocity.y)
	if position.y < -6: reset()
	speed = Vector2(velocity.x,velocity.z).length()
	cam.position.y = lerpf(cam.position.y,0.92 if slide>0 else 1.56,dt*15)
	cam.fov = lerpf(cam.fov,80+minf(14,speed*0.42)+kick,dt*10)
	kick = move_toward(kick,0,dt*30)
	lean = lerpf(lean,(-move.x*0.025- (0.046 if slide>0 else 0))*game.motion,dt*9)
	cam.rotation.z = lean
	hands.animate(dt,speed,not is_on_floor(),slide>0,game.kind)
