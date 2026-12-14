extends SceneTree

const STEPS := 480
const DT := 1.0/120.0

func run_batch(n:int) -> void:
	var pos := PackedVector3Array()
	var home := PackedVector3Array()
	var speed := PackedFloat32Array()
	for i in n:
		var slot := Vector3(i*17%111-55, i*23%71-35, i*11%63-45)
		home.append(slot)
		pos.append(slot+Vector3(i%200-100, 24, 60))
		speed.append(184 if i%3 else 213)
	var start := Time.get_ticks_usec()
	for step in STEPS:
		var t := step*DT
		var anchor := Vector3(110*sin(t*1.6),20*cos(t),-68*t)
		for i in n:
			var local := home[i]+Vector3(4*cos(t+i),6*sin(t*1.3+i),6*cos(t*.8+i))
			var diff := (anchor+local)-pos[i]
			var vel := (diff*3.).limit_length(speed[i])
			pos[i] += vel*DT
	var us := (Time.get_ticks_usec()-start)/float(STEPS)
	var x := 0.
	var y := 0.
	var z := 0.
	for i in n:
		var weight := float(i%17+1)/n
		x += pos[i].x*weight
		y += pos[i].y*weight
		z += pos[i].z*weight
	print("RESULT %d %.9f %.9f %.9f %.9f"%[n,us,x,y,z])

func _initialize():
	for n in [24,120,500,2000]:
		for repetition in 8:
			run_batch(n)
	quit()
