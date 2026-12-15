CC ?= cc
CFLAGS ?= -O2 -g
CPPFLAGS += $(shell pkg-config --cflags sdl2 freetype2 vulkan)
CFLAGS += -std=c11 -Wall -Wextra
LDLIBS = $(shell pkg-config --libs sdl2 freetype2 vulkan) -lm
ifeq ($(OS),Windows_NT)
CPPFLAGS += -DSDL_MAIN_HANDLED -DNOMINMAX
LDLIBS += -lws2_32 -luserenv -lbcrypt -ladvapi32 -lntdll -lsynchronization -ldbghelp -lkernel32 -luser32 -lshell32
EXT = .exe
else
LDLIBS += -ldl -pthread
endif
GLSL ?= $(shell command -v glslangValidator || command -v glslang)
OBJ = atlas.o directory.o deck_map.o survey.o port.o port_art.o port_race.o dispatch.o port_parts.o carrier.o life.o recovery.o residence.o observatory.o parts.o outfitting.o voyage.o quarters.o corridor.o roster.o eclipse.o yard.o bazaar.o social.o engineering.o auto.o modules.o module_fx.o dimensions.o orders.o crew.o crew_ai.o crew_menu.o crewpads.o rack.o grips.o canopy.o wrist.o helm.o console.o scope.o systems.o vector.o auxiliary.o panels.o bridge.o architecture.o habitat.o interior.o room.o walk.o journal.o ftl.o navigation.o transit.o passage.o interdict.o homestead.o bounty.o import_godot.o options.o locale.o radio.o profile.o ops.o arsenal.o career.o market.o battle.o fleet.o main.o menu.o draw.o field.o ship.o hud.o audio.o gpu.o
SHADERS = sky.vert.spv sky.frag.spv ui.vert.spv ui.frag.spv
.PHONY: all check clean
all: starfall$(EXT)
starfall$(EXT): $(OBJ) libsim.a $(SHADERS) Pilot.otf
	$(CC) $(LDFLAGS) $(OBJ) libsim.a $(LDLIBS) -o $@
social.o crew_ai.o: watch.inc
recovery.o: recovery_art.inc
ship.o: hull_detail.inc capital.inc
%.o: %.c $(wildcard *.h)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@
libsim.a: sim.rs
	rustc --edition=2021 -C opt-level=3 -C panic=abort --crate-type staticlib $< -o $@
%.spv: %
	$(GLSL) -V $< -o $@
check: starfall$(EXT)
	rustc --edition=2021 --test sim.rs -o tests$(EXT)
	./tests$(EXT)
	./starfall$(EXT) --test
clean:
	$(RM) $(OBJ) $(SHADERS) libsim.a tests$(EXT) starfall$(EXT)
