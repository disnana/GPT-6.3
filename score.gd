extends Node
## "Ion sunset" — original adaptive 125 BPM score. The 16-bar transport
## runs continuously, adding layers as the simulation reports danger.
## All wavetables, percussion and interface cues are built once at startup.
const RATE := 22050
const STEP := 60.0 / 125.0 / 4.0
const CHORDS := [
	[28, 55, 59, 62, 66], [28, 54, 59, 64, 67],
	[36, 55, 59, 62, 64], [33, 55, 60, 64, 71],
	[31, 55, 59, 62, 69], [38, 54, 57, 62, 64],
	[36, 55, 60, 64, 67], [35, 54, 57, 63, 66],
]
const THEME := [
	[71, 0, 0, 66, 67, 0, 0, 71], [0, 76, 0, 0, 74, 0, 71, 0],
	[67, 0, 0, 62, 64, 0, 0, 67], [0, 69, 0, 0, 71, 72, 0, 76],
	[74, 0, 0, 71, 69, 0, 0, 67], [66, 0, 0, 62, 64, 0, 66, 69],
	[67, 0, 0, 64, 62, 0, 60, 0], [63, 0, 66, 0, 71, 0, 75, 0],
]
const EVENTS := {
	"engine":1.0, "pulse":0.23, "burst":0.63, "enemy":0.34,
	"impact":0.37, "hit":0.49, "kill":1.25, "boost":0.81,
	"roll":0.57, "drift":0.67, "lock":0.31, "gate":0.88,
	"pad":3.2, "pluck":1.14, "lead":1.2, "bass":0.41,
	"kick":0.45, "snare":0.31, "hat":0.1,
	"nova":1.65, "lance":0.62, "stasis":1.34, "ascend":1.56,
	"spool":0.68, "warp":1.04, "scan":0.135, "sale":0.46, "promotion":1.58,
	"buy":0.29, "denied":0.32, "reward":0.86,
}
const LOCK_STEPS := [0, 2, 3, 7, 10, 12]
const PROMOTION := [329.63, 493.88, 659.26, 987.77, 1318.51]
const ASCENT := [164.81, 246.94, 329.63, 493.88, 659.26, 739.99, 987.77]
const REWARD := [659.26, 830.61, 987.77, 1318.51]
var _engine := AudioStreamPlayer.new()
var _rpm := 0.0
var _silent := false
var music_volume := 1.0
var effects_volume := 1.0
var _samples := {}
var _target := 0.0
var _energy := 0.0
var _time := 0.0
var _step := 0
var _music: Array[AudioStreamPlayer] = []
var _effects: Array[AudioStreamPlayer] = []
var _rng := RandomNumberGenerator.new()
var _cooldowns := {}
var _bus: StringName
var _mix: StringName
var _clock := 0.0
var _sector := -1
var _hunt := false
var _duck := 0.0

# Keep the transport running through menu changes and launches.
func route(sector: int, hunt: bool) -> void:
	_sector = sector
	_hunt = hunt
	if sector < 0:
		_rpm = 0.0
		_energy = 0.0

# Play once per slot, even when a slow video frame spans two acquisitions.
func acquire(slots: int) -> void:
	if not is_node_ready() or slots < 1 or slots > LOCK_STEPS.size():
		return
	_voice("scan", _pitch(LOCK_STEPS[slots-1]), 0.33 * effects_volume)
	if slots == LOCK_STEPS.size():
		_voice("pluck", _pitch(7), 0.19 * effects_volume)

func _ready() -> void:
	_rng.seed = 9933
	for key in EVENTS:
		_samples[key] = _synth(key, EVENTS[key])
	_bus = "Ion_" + str(get_instance_id())
	var idx := AudioServer.bus_count
	AudioServer.add_bus()
	_mix = "Reactor_" + str(get_instance_id())
	AudioServer.set_bus_name(idx, _mix)
	var limiter := AudioEffectHardLimiter.new()
	limiter.ceiling_db = -1.0
	AudioServer.add_bus_effect(idx, limiter)
	idx += 1
	AudioServer.add_bus()
	AudioServer.set_bus_name(idx, _bus)
	AudioServer.set_bus_send(idx, _mix)
	var room := AudioEffectReverb.new()
	room.room_size = 0.84
	room.damping = 0.53
	room.wet = 0.15
	room.dry = 1.0
	AudioServer.add_bus_effect(idx, room)
	_silent = DisplayServer.get_name() == "headless" and not "--audio-test" in OS.get_cmdline_user_args()
	_engine.stream = _samples["engine"]
	_engine.bus = _mix
	_engine.volume_db = -55.0
	add_child(_engine)
	if not _silent:
		_engine.play()
	for i in 56:
		var player := AudioStreamPlayer.new()
		if i < 32:
			_music.append(player)
			player.bus = _bus
		else:
			_effects.append(player)
			player.bus = _mix
		add_child(player)

func _exit_tree() -> void:
	var idx := AudioServer.get_bus_index(_bus)
	if idx > 0:
		AudioServer.remove_bus(idx)
	idx = AudioServer.get_bus_index(_mix)
	if idx > 0:
		AudioServer.remove_bus(idx)

func drive(dt: float, throttle: float, boost: bool, tension: float) -> void:
	_target = clampf(tension, 0.0, 1.0)
	var target_rpm := clampf(throttle, 0.0, 1.0) + (0.6 if boost else 0.0)
	_rpm = lerpf(_rpm, target_rpm, 1.0 - exp(-dt * (6.0 if boost else 3.7)))
	_engine.pitch_scale = 0.62 + 0.74 * _rpm
	_engine.volume_db = linear_to_db(maxf(0.00001, (0.026 + 0.069 * _rpm) * effects_volume))

func _voice(key: String, pitch: float, gain: float, score := false) -> void:
	if _silent or gain < 0.0001:
		return
	var pool := _music if score else _effects
	for p in pool:
		if not p.playing:
			p.stream = _samples[key]
			p.pitch_scale = pitch
			p.volume_db = linear_to_db(gain * 0.53)
			p.play()
			return

func play(event: String) -> void:
	if not is_node_ready() or _clock < _cooldowns.get(event, 0):
		return
	_cooldowns[event] = _clock + (135 if event in ["enemy", "hit", "kill", "lock"] else 48)
	if event in ["promotion", "warp", "sale"]:
		_duck = maxf(_duck, 1.1 if event == "promotion" else 0.55)
	if event in ["win", "lose"]:
		var notes := [52, 59, 64, 68, 78] if event == "win" else [48, 55, 59, 64]
		# The promotion fanfare has its own melody over the win chord.
		var attack := 0.08 if _clock < _cooldowns.get("promotion", 0) else 0.23
		for n in notes:
			_voice("pluck", _pitch(n - 69), attack * effects_volume)
			_voice("pad", _pitch(n - 57), 0.11 * effects_volume)
	elif _samples.has(event) and event != "engine":
		var gain: float = {"pulse":0.34, "impact":0.27, "enemy":0.21, "lock":0.24,
			"drift":0.31, "kill":0.53, "burst":0.52, "nova":0.57, "lance":0.41,
			"spool":0.34, "warp":0.56, "sale":0.31, "promotion":0.41,
			"buy":0.31, "denied":0.31, "reward":0.37}.get(event, 0.42)
		var tuned := event in ["spool","warp","sale","promotion","lock","gate","ascend","reward","buy","denied","stasis"]
		var pitch := 1.0 if tuned else _rng.randf_range(0.935,1.065)
		_voice(event, pitch, gain * effects_volume)

func _pitch(semitones: int) -> float:
	return pow(2.0, semitones / 12.0)

func _process(delta: float) -> void:
	_clock += delta * 1000.0
	_energy = move_toward(_energy, _target, delta * 0.85)
	_duck = maxf(0.0, _duck - delta)
	var level := linear_to_db(maxf(0.00001, music_volume)) - 4.0 * smoothstep(0.0, 0.5, _duck)
	AudioServer.set_bus_volume_db(AudioServer.get_bus_index(_bus), level)
	_time -= delta
	if _time <= 0.0:
		_tick()
		_time = maxf(0.0, _time + STEP)
		_step = (_step + 1) % 256

func _tick() -> void:
	var bar := (_step >> 4) % 8
	var beat := _step % 16
	var chord: Array = CHORDS[bar]
	var e := maxf(_energy, 0.78) if _hunt else _energy
	if beat == 0:
		for i in range(1, 5):
			_voice("pad", _pitch(chord[i] - 57), 0.088, true)
		_voice("pad", _pitch(chord[0] - 40), 0.09, true)
	# Dock ambience leaves the midrange free for interface sounds.
	if _sector < 0:
		if beat in [0, 6, 12]:
			var tone: int = chord[1 + ((bar + (beat >> 1)) % 4)]
			_voice("pluck", _pitch(tone - 57), 0.12, true)
		return
	# Each route keeps the harmony but changes the rhythmic answer.
	if _hunt and beat in [0, 3, 6, 8, 11, 14]:
		_voice("kick", 0.76, 0.28, true)
		_voice("lead", _pitch(chord[1] - 81), 0.105, true)
	elif _sector == 0 and beat in [5, 11]:
		_voice("pluck", _pitch(chord[4] - 57), 0.073, true)
	elif _sector == 1 and beat in [3, 7, 10, 15]:
		_voice("hat", 0.67, 0.092, true)
		_voice("bass", _pitch(chord[0] - 21), 0.13, true)
	elif _sector == 2 and beat in [0, 6, 10]:
		_voice("lead", _pitch(chord[2] - 81), 0.17, true)
	if beat % 2 == 0:
		var eighth := beat >> 1
		var note: int = THEME[bar][eighth]
		if note:
			_voice("lead" if _step >= 128 else "pluck", _pitch(note - 69), 0.14, true)
		var octave := 12 if eighth in [1, 5, 7] else 0
		_voice("bass", _pitch(chord[0] + octave - 33), 0.087 + 0.155 * e, true)
	if beat % 2 or e > 0.6:
		var degree: int = [1, 2, 3, 2, 4, 3, 2, 3][beat % 8]
		_voice("pluck", _pitch(chord[degree] - 57), 0.024 + 0.05 * e, true)
	if beat % 4 == 0 and not _hunt:
		_voice("kick", 1.0, 0.13 + 0.26 * e, true)
	if beat in [4, 12] or (bar == 7 and beat in [14,15]):
		_voice("snare", 1.0, 0.04 + e * 0.18, true)
	if beat % 4 == 2 or (e > 0.65 and beat % 2):
		_voice("hat", 1.0, 0.024 + e * 0.079, true)

func _synth(key: String, duration: float) -> AudioStreamWAV:
	var count := int(duration * RATE)
	var data := PackedByteArray()
	data.resize(count * 2)
	var slow := 0.0
	var fast := 0.0
	for i in count:
		var t := i / float(RATE)
		var u := t / duration
		var w := TAU * t
		var noise := _rng.randf_range(-1.0, 1.0)
		slow += 0.044 * (noise - slow)
		fast += 0.32 * (noise - fast)
		var air := fast - slow
		var high := noise - fast
		var y := 0.0
		match key:
			"pad":
				var a := 220*w
				y = (sin(a)+sin(a*1.005)+0.51*sin(a*2.003)+0.37*sin(a*2.99)+0.21*sin(a*4.02)+0.15*sin(a*5.01))*0.31
				y *= smoothstep(0.0, 0.1, u) * (1.0 - smoothstep(0.34, 1.0, u))
			"pluck":
				var a := 440*w
				y = (sin(a+2.8*sin(2*a)*exp(-26*t)) + 0.33*sin(3.004*a))*exp(-8.8*t)
			"lead":
				var a := w*440 + 0.21*sin(w*5.3)
				y = (sin(a)+sin(1.007*a)+0.4*sin(2*a)+0.31*sin(3*a)+0.22*sin(5.02*a))*0.38*exp(-3.6*t)
			"bass":
				var a := w*55
				y = (sin(a)+0.48*sin(2*a)+0.38*sin(3*a)+0.27*sin(4*a)+0.19*sin(5*a))*exp(-9*t)
			"engine":
				y = (sin(53*w) + sin(55*w) + 0.46*sin(108*w) + 0.19*sin(432*w+2*sin(11*w))) * 0.38 + 1.65*slow + 0.28*air
			"pulse", "enemy":
				var f := 207.0 if key == "pulse" else 112.0
				var a := w*f + 73*(1-exp(-64*t))
				y = (sin(a+0.73*sin(2*a))+0.44*sin(a*1.05)+air)*exp(-16*t)
			"burst":
				y = (sin(w*89+35*(1-exp(-45*t))+1.5*sin(w*270))+2.8*slow+0.8*air)*exp(-6*t)
			"nova":
				# A brief implosion followed by a low expanding shockwave.
				y = (sin(180*(1-exp(-24*t))) + air) * 0.55 * exp(-22*t)
				var d := t - 0.094
				if d > 0.0:
					var a := TAU*43*d + 35*(1-exp(-39*d))
					y += (sin(a) + 0.58*sin(2.02*a) + 4.4*slow + 1.1*air) * exp(-3.1*d)
					y += 0.22*sin(TAU*329.63*d + 3*sin(16*d))*exp(-1.9*d)
			"lance":
				var a := w*247 + 134*(1-exp(-71*t))
				y = (sin(a + 2.1*sin(3*a)*exp(-8*t)) + 0.62*sin(a*1.012) + air) * exp(-6*t)
				y += sin(w*82)*exp(-13*t)
			"stasis":
				# Descending glass harmonics converge as the flutter slows.
				var a := 329.63*w + 188*(1-exp(-6*t))
				var tremolo := 0.65 + 0.35*cos(w*(15-7*u))
				y = (sin(a)+sin(1.5*a)+0.46*sin(3*a)+0.49*air)*tremolo*exp(-2.3*t)
			"ascend", "reward":
				var rising := key == "ascend"
				var tones := ASCENT if rising else REWARD
				for j in tones.size():
					var d := t - j*(0.105 if rising else 0.078)
					if d <= 0:
						break
					var a: float = TAU*d*tones[j]
					y += (sin(a)+0.24*sin(2.01*a))*0.65*exp(-d*(3.6 if rising else 6.5))
				if rising:
					y += (slow+0.31*sin(82.41*w))*sin(PI*u)
			"scan":
				var a := 659.26*w + 1.6*(1.0-exp(-160*t))
				y = (sin(a) + 0.28*sin(2*a))*exp(-26*t)
			"spool":
				# 680 ms intake matches the anchor wind-up.
				var a := w*(61.0+163.0*u*u)
				y = (sin(a)+0.43*sin(1.5*a)+1.8*air)*smoothstep(0.0,0.83,u)
			"warp":
				var a := w*49.0 + 98.0*(1.0-exp(-30.0*t))
				y = (sin(a)+0.59*sin(2*a)+3.7*slow+air)*exp(-4*t)
				y += (sin(w*329.63)+sin(w*493.88))*0.38*sin(PI*u)*exp(-1.4*t)
			"sale":
				for j in 3:
					var d := t - j*0.052
					if d > 0.0:
						var a: float = TAU*d*[987.77,1318.51,1661.22][j]
						y += (sin(a)+0.33*sin(2.47*a))*exp(-18*d)
			"promotion":
				for j in PROMOTION.size():
					var d := t - j*STEP
					if d > 0.0:
						var a: float = TAU*d*PROMOTION[j]
						y += (sin(a)+sin(a*0.501))*0.55*exp(-3.8*d)
			"buy":
				y = sin(w*740)*exp(-34*t)
				if t > 0.073:
					y += sin((t-0.073)*TAU*1108.73)*exp(-18*(t-0.073))
			"denied":
				var d := fmod(t,0.16)
				var a: float = TAU*d*(196 if t < 0.16 else 146.83)
				y = (sin(a)+0.39*sin(3*a)+0.26*sin(5*a))*exp(-19*d)*smoothstep(0.0,0.004,d)
			"impact", "hit", "kill":
				var f := 52.0 if key == "kill" else (87.0 if key == "hit" else 139.0)
				y = (sin(w*f + 19*(1-exp(-57*t))) + 3.1*slow + air + 0.34*high) * exp(-5*u)
				if key == "hit":
					y += sin(w*260+1.3*sin(w*289))*exp(-7*t)*0.66
			"roll", "drift", "boost":
				var env := sin(PI*pow(u,0.63))
				y = (slow*3.8 + air*0.55)*env
				var sweep := -95.0 if key == "drift" else 135.0
				y += 0.48*sin(w*(210.0+sweep*u)+2*sin(w*58))*env
				if key == "boost":
					y += sin(w*47+8*(1-exp(-56*t)))*exp(-4*t)
			"lock":
				y = (sin(w*988)+0.32*sin(w*1976))*exp(-20*fmod(t,0.155))
			"gate":
				for j in 4:
					var d := t - j*0.068
					if d > 0.0:
						y += 0.59*sin(TAU*d*[494,659,740,988][j])*exp(-8*d)
			"kick":
				y = sin(w*49 + 22*(1-exp(-48*t))) * exp(-8*t)
			"snare":
				y = exp(-16*t) * (sin(w*177 + 3*(1-exp(-120*t))) * exp(-18*t) + air*1.45 + high*0.43)
			"hat":
				y = high * exp(-42*t)
		var edge := minf(1.0, minf(i / 35.0, (count - 1 - i) / 340.0))
		data.encode_s16(i*2, int(tanh(y)*edge*32767.0))
	var sample := AudioStreamWAV.new()
	sample.format = AudioStreamWAV.FORMAT_16_BITS
	sample.mix_rate = RATE
	if key == "engine":
		sample.loop_mode = AudioStreamWAV.LOOP_FORWARD
		sample.loop_end = count
	sample.data = data
	return sample
