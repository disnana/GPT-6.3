extends Node
## "Light on the last stair" — original score and spell synthesis.
## Samples are generated only at load. The transport keeps playing through
## changes of intensity so the beat never restarts at a wave boundary.

const RATE := 22050
const STEP := 60.0 / 112.5 / 4.0
const CHORDS := [
	[38, 53, 57, 60, 64], [34, 53, 57, 62, 65],
	[31, 50, 53, 58, 62], [36, 52, 55, 60, 62],
	[38, 53, 57, 60, 64], [33, 53, 57, 60, 65],
	[34, 53, 57, 62, 65], [33, 52, 55, 61, 64],
]
const THEME := [
	[74, 0, 0, 69, 72, 0, 76, 77], [0, 0, 76, 0, 74, 0, 69, 0],
	[70, 0, 0, 65, 69, 0, 67, 0], [64, 0, 67, 0, 0, 72, 0, 76],
	[77, 0, 0, 76, 74, 0, 81, 0], [0, 0, 79, 77, 76, 0, 72, 0],
	[74, 0, 0, 69, 70, 0, 65, 0], [69, 0, 73, 0, 76, 0, 0, 0],
]
const EVENTS := {
	"cast0": 0.50, "cast1": 0.56, "cast2": 0.36,
	"impact0": 0.48, "impact1": 0.65, "impact2": 0.32,
	"combo": 1.25, "dash": 0.52, "slide": 0.63, "jump": 0.32,
	"hurt": 0.51, "kill": 0.78, "enemy": 0.44,
	"pad": 3.8, "harp": 1.45, "reed": 1.5, "bass": 0.53,
	"kick": 0.48, "snare": 0.32, "hat": 0.1,
}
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

func _ready() -> void:
	_rng.seed = 7273
	for key in EVENTS:
		_samples[key] = _synth(key, EVENTS[key])
	_bus = "Vault_" + str(get_instance_id())
	var idx := AudioServer.bus_count
	AudioServer.add_bus()
	_mix = "Summit_" + str(get_instance_id())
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
	room.wet = 0.23
	room.dry = 1.0
	AudioServer.add_bus_effect(idx, room)
	for i in 52:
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

func intensity(value: float) -> void:
	_target = clampf(value, 0.0, 1.0)

func _voice(key: String, pitch: float, gain: float, score := false) -> void:
	if gain < 0.0001:
		return
	var pool := _music if score else _effects
	for p in pool:
		if not p.playing:
			p.stream = _samples[key]
			p.pitch_scale = pitch
			p.volume_db = linear_to_db(gain * 0.53)
			p.play()
			return

func play(event: String, kind: int = 0) -> void:
	if not is_node_ready():
		return
	var key := event + str(clampi(kind, 0, 2)) if event in ["cast", "impact"] else event
	var now := _clock
	if now < _cooldowns.get(key, 0):
		return
	_cooldowns[key] = now + (140 if event in ["enemy", "combo", "hurt"] else 45)
	if event in ["win", "upgrade", "lose"]:
		var notes: Array = {"win":[50, 57, 62, 66, 74], "upgrade":[62, 69, 76],
			"lose":[43, 50, 53, 58]}[event]
		for n in notes:
			_voice("harp", _pitch(n - 69), 0.23 * effects_volume)
			_voice("pad", _pitch(n - 57), 0.11 * effects_volume)
	elif _samples.has(key):
		var gain: float = {"cast":0.37, "impact":0.28, "enemy":0.19, "jump":0.28,
			"slide":0.34, "combo":0.53}.get(event, 0.42)
		_voice(key, _rng.randf_range(0.94, 1.06), gain * effects_volume)

func _pitch(semitones: int) -> float:
	return pow(2.0, semitones / 12.0)

func _process(delta: float) -> void:
	_clock += delta * 1000.0
	_energy = move_toward(_energy, _target, delta * 0.85)
	AudioServer.set_bus_volume_db(AudioServer.get_bus_index(_bus), linear_to_db(maxf(0.00001, music_volume)))
	_time -= delta
	if _time <= 0.0:
		_tick()
		_time = maxf(0.0, _time + STEP)
		_step = (_step + 1) % 256

func _tick() -> void:
	var bar := (_step >> 4) % 8
	var beat := _step % 16
	var chord: Array = CHORDS[bar]
	var e := _energy
	if beat == 0:
		for i in range(1, 5):
			_voice("pad", _pitch(chord[i] - 57), 0.081, true)
		_voice("pad", _pitch(chord[0] - 45), 0.11, true)
	if beat % 2 == 0:
		var eighth := beat >> 1
		var note: int = THEME[bar][eighth]
		if note:
			_voice("reed" if _step >= 128 else "harp", _pitch(note - 69), 0.145, true)
		var degree: int = [1, 3, 2, 4, 2, 3, 4, 3][eighth]
		_voice("harp", _pitch(chord[degree] - 69), 0.016 + 0.068 * e, true)
		_voice("bass", _pitch(chord[0] - 33), (0.22 if beat % 4 == 0 else 0.105) * e, true)
	if beat in [0, 6, 10, 12]:
		_voice("kick", 1.0 if beat == 0 else 1.18, e * (0.37 if beat == 0 else 0.26), true)
	if beat in [4, 12]:
		_voice("snare", 1.0, e * e * 0.22, true)
	if beat % 4 == 2 or (bar % 2 and beat in [13, 15]):
		_voice("hat", 1.0, e * 0.085, true)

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
				var a := 220.0 * w
				y = (sin(a) + sin(1.006*a) + 0.55*sin(2.001*a) + 0.22*sin(3.002*a) + 0.08*sin(5.0*a)) * 0.38
				y *= smoothstep(0.0, 0.14, u) * (1.0 - smoothstep(0.43, 1.0, u))
			"harp":
				var a := w * 440.0
				y = (sin(a + 1.4*sin(a*2.003)*exp(-16*t)) + 0.38*sin(a*2.001) + 0.17*sin(a*4.01)) * exp(-4*t) * 0.7
			"reed":
				var a := 440*w + 0.27*sin(w*5.2)
				y = (sin(a) + 0.55*sin(a*1.004) + 0.35*sin(2*a) + 0.1*air) * 0.55 * smoothstep(0.0,0.08,t) * exp(-2.7*t)
			"bass":
				y = (sin(w*55) + 0.38*sin(w*110) + 0.23*sin(w*165) + 0.12*sin(w*220)) * exp(-8*t) * 0.76
			"kick":
				y = sin(w*49 + 22*(1-exp(-48*t))) * exp(-8*t)
			"snare":
				y = exp(-16*t) * (sin(w*177 + 3*(1-exp(-120*t))) * exp(-18*t) + air*1.45 + high*0.43)
			"hat":
				y = high * exp(-42*t)
			"cast0", "impact0":
				var f := 65.0 if key == "impact0" else 137.0
				y = (sin(w*f + 17*(1-exp(-56*t))) * exp(-16*t) + 2.9*slow + 0.68*air + high*pow(maxf(noise,0.0),12.0)) * exp(-6*t)
			"cast1", "impact1":
				var a := w * (732.0 if key == "cast1" else 1098.0)
				y = (sin(a) + 0.56*sin(a*1.51) + 0.44*sin(a*2.71))*exp(-8*t)*0.47 + (air + high*0.53)*exp(-19*t) + sin(w*182)*exp(-25*t)*0.73
			"cast2", "impact2":
				var f := 144.0 if key == "cast2" else 81.0
				y = (sin(w*f + 4.0*sin(w*736)*exp(-18*t) + fast*1.7) + high*0.41)*exp(-10*t)
			"combo":
				y = (sin(w*52 + 21*(1-exp(-45*t))) + 2.8*slow + air) * exp(-5*t)
				y += (sin(w*587) + sin(w*881) + sin(w*1174))*0.21*exp(-2.7*t)
			"dash", "jump", "slide":
				var envelope := sin(PI*pow(u,0.55))
				y = (slow*3.1 + air*0.56)*envelope
				if key != "slide":
					y += sin(w*(74+u*236))*0.44*envelope
				else:
					y += high*noise*0.44*envelope
			"hurt":
				y = (sin(w*75 + 5*slow) + 0.68*sin(w*79) + air)*exp(-7*t)
			"enemy":
				y = (sin(w*(312-95*u)) + 0.61*sin(w*(324-95*u)) + air)*exp(-6*t)*0.62
			"kill":
				y = (sin(w*440) + sin(w*659) + 0.5*sin(w*1319))*0.43*exp(-5*t) + slow*2*exp(-15*t)
		var edge := minf(1.0, minf(i / 35.0, (count - 1 - i) / 340.0))
		data.encode_s16(i*2, int(tanh(y)*edge*32767.0))
	var sample := AudioStreamWAV.new()
	sample.format = AudioStreamWAV.FORMAT_16_BITS
	sample.mix_rate = RATE
	sample.data = data
	return sample
