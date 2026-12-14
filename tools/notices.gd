extends SceneTree

# Generate offline notices from the same editor version as the build.
func _initialize() -> void:
	var out := FileAccess.open("res://build/GODOT_COPYRIGHT.txt", FileAccess.WRITE)
	if not out:
		push_error("Cannot write third-party notices to build/")
		quit(1)
		return
	for component in Engine.get_copyright_info():
		out.store_line(component.name)
		for part in component.parts:
			out.store_line("Files: " + ", ".join(part.files))
			for line in part.copyright:
				out.store_line("Copyright: " + line)
			out.store_line("License: " + part.license + "\n")
	var licenses := Engine.get_license_info()
	for key in licenses:
		out.store_line(key + "\n" + licenses[key] + "\n")
	out.close()
	quit()
