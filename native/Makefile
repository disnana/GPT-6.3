CC ?= cc
CFLAGS ?= -O2 -g
CPPFLAGS += $(shell pkg-config --cflags sdl2 freetype2 vulkan)
LDLIBS = $(shell pkg-config --libs sdl2 freetype2 vulkan) -lm -ldl -pthread
CFLAGS += -std=c11 -Wall -Wextra
OBJ = main.o menu.o draw.o field.o ship.o hud.o audio.o gpu.o
SHADERS = sky.vert.spv sky.frag.spv ui.vert.spv ui.frag.spv
.PHONY: all check clean
all: starfall
starfall: $(OBJ) libsim.a $(SHADERS) Pilot.otf
	$(CC) $(LDFLAGS) $(OBJ) libsim.a $(LDLIBS) -o $@
%.o: %.c star.h app.h
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@
libsim.a: sim.rs
	rustc --edition=2021 -C opt-level=3 -C panic=abort --crate-type staticlib $< -o $@
%.spv: %
	glslangValidator -V $< -o $@
check: starfall
	rustc --edition=2021 --test sim.rs -o tests
	./tests
	./starfall --test
clean:
	$(RM) $(OBJ) $(SHADERS) libsim.a tests starfall
