extends SceneTree
## Verify the actual mixed bus, including voices, routing and the peak limiter.
func _initialize() -> void:
	check.call_deferred()

func check() -> void:
	var before := AudioServer.bus_count
	var score := preload("res://score.gd").new()
	root.add_child(score)
	assert(AudioServer.bus_count == before + 2)
	for key in score.EVENTS:
		var pcm: PackedByteArray = score._samples[key].data
		assert(pcm.size() == 2 * int(score.EVENTS[key] * score.RATE))
		assert(pcm.decode_s16(0) == 0 and pcm.decode_s16(pcm.size()-2) == 0)
		var peak := 0
		for i in range(0, pcm.size(), 2):
			peak = maxi(peak, absi(pcm.decode_s16(i)))
		assert(peak > 1024 and peak < 32767)
	score._silent = false
	var record := AudioEffectRecord.new()
	AudioServer.add_bus_effect(0, record)
	record.set_recording_active(true)
	for sector in range(-1, 3):
		score.route(sector, sector == 2)
		score.drive(0.2, 0.6, false, 0.7)
		for beat in 16:
			score._step = beat
			score._tick()
		match sector:
			-1: score.play("sale")
			0: score.play("spool")
			1: score.play("warp")
			2: score.play("promotion")
		for slot in range(1, 7):
			score.acquire(slot)
		await create_timer(0.15, true, false, true).timeout
	record.set_recording_active(false)
	var mixed := record.get_recording()
	var data := mixed.data
	var max_sample := 0
	for i in range(0, data.size(), 2):
		max_sample = maxi(max_sample, absi(data.decode_s16(i)))
	assert(max_sample > 512 and max_sample < 32767)
	AudioServer.remove_bus_effect(0, AudioServer.get_bus_effect_count(0)-1)
	score.free()
	await create_timer(0.25, true, false, true).timeout
	assert(AudioServer.bus_count == before)
	print("STARFALL_AUDIO_PASS peak=", max_sample, " samples=", data.size()/2)
	quit()
