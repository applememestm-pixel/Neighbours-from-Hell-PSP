TARGET = nfh-season1-runtime
OBJS = startup.o cezeos_intro.o music.o main.o menu_nav.o game_state.o src-v6/engine/graphics/g2d.o src-v6/engine/graphics/glib2d.o src-v6/engine/pc_import/pc_scene.o src-v6/engine/pc_import/gameplay_import.o src-v6/engine/pc_import/episode_runtime.o src-v6/engine/pc_import/episode_visuals.o src-v6/engine/json/cJSON.o
INCDIR = src-v6 src-v6/engine/graphics src-v6/engine/pc_import src-v6/engine/json
CFLAGS = -G0 -O2 -Wall -Wextra -MMD -MP
CXXFLAGS = $(CFLAGS)
ASFLAGS = $(CFLAGS)
BUILD_PRX = 1
PSP_FW_VERSION = 660
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = NFH Season1 Debug Audio
LIBS = -lpspinit_kernel_660 -lpspaudio -lpspgu -lpspge -lpspdisplay -lpsppower -lpspctrl -lpng -lz -lm -lpspvram
ifneq ($(MAKECMDGOALS),test-native)
PSPSDK ?= $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
endif

.PHONY: test-native
test-native:
	gcc -std=c99 -Wall -Wextra -Werror menu_nav.c test_menu_nav.c -o /tmp/nfh-menu-nav-test
	/tmp/nfh-menu-nav-test
	gcc -std=c99 -Wall -Wextra -Werror game_state.c test_game_state.c -o /tmp/nfh-level-peep-test
	/tmp/nfh-level-peep-test
	gcc -std=c99 -Wall -Wextra -Werror test_gameplay_manifest.c src-v6/engine/pc_import/gameplay_import.c src-v6/engine/json/cJSON.c -Isrc-v6/engine/pc_import -Isrc-v6/engine/json -o /tmp/nfh-gameplay-manifest-test
	/tmp/nfh-gameplay-manifest-test
	gcc -std=c99 -Wall -Wextra -Werror test_episode_runtime.c src-v6/engine/pc_import/episode_runtime.c src-v6/engine/pc_import/gameplay_import.c src-v6/engine/pc_import/pc_scene.c src-v6/engine/json/cJSON.c -Isrc-v6/engine/pc_import -Isrc-v6/engine/json -o /tmp/nfh-episode-runtime-test
	/tmp/nfh-episode-runtime-test
	gcc -std=c99 -Wall -Wextra -Werror test_all_episode_recipes.c src-v6/engine/pc_import/episode_runtime.c src-v6/engine/pc_import/gameplay_import.c src-v6/engine/pc_import/pc_scene.c src-v6/engine/json/cJSON.c -Isrc-v6/engine/pc_import -Isrc-v6/engine/json -o /tmp/nfh-all-episode-recipes-test
	/tmp/nfh-all-episode-recipes-test
	gcc -std=c99 -Wall -Wextra -Werror test_recipe_sequences.c src-v6/engine/pc_import/episode_runtime.c src-v6/engine/pc_import/gameplay_import.c src-v6/engine/pc_import/pc_scene.c src-v6/engine/json/cJSON.c -Isrc-v6/engine/pc_import -Isrc-v6/engine/json -o /tmp/nfh-recipe-sequences-test
	/tmp/nfh-recipe-sequences-test
	gcc -std=c99 -Wall -Wextra -Werror test_pc_scene.c src-v6/engine/pc_import/pc_scene.c src-v6/engine/json/cJSON.c -Isrc-v6/engine/pc_import -Isrc-v6/engine/json -o /tmp/nfh-pc-scene-test
	/tmp/nfh-pc-scene-test runtime_data/episodes
	gcc -std=c99 -Wall -Wextra -Werror test_episode_visuals.c src-v6/engine/pc_import/episode_visuals.c src-v6/engine/pc_import/gameplay_import.c src-v6/engine/pc_import/pc_scene.c src-v6/engine/json/cJSON.c -Isrc-v6/engine/pc_import -Isrc-v6/engine/json -o /tmp/nfh-episode-visual-test
	/tmp/nfh-episode-visual-test
	gcc -std=c99 -Wall -Wextra -Werror test_neighbor_events.c src-v6/engine/pc_import/episode_runtime.c src-v6/engine/pc_import/gameplay_import.c src-v6/engine/pc_import/pc_scene.c src-v6/engine/json/cJSON.c -Isrc-v6/engine/pc_import -Isrc-v6/engine/json -o /tmp/nfh-neighbor-events-test
	/tmp/nfh-neighbor-events-test
	gcc -std=c99 -Wall -Wextra -Werror test_tutorial_v15.c src-v6/engine/pc_import/episode_runtime.c src-v6/engine/pc_import/gameplay_import.c src-v6/engine/pc_import/pc_scene.c src-v6/engine/json/cJSON.c -Isrc-v6/engine/pc_import -Isrc-v6/engine/json -o /tmp/nfh-tutorial-v15-test
	/tmp/nfh-tutorial-v15-test

.PHONY: test-menu-nav
test-menu-nav:
	gcc -std=c99 -Wall -Wextra -Werror menu_nav.c test_menu_nav.c -o /tmp/nfh-menu-nav-test
	/tmp/nfh-menu-nav-test

# Shared HUD struct and generated text tables.
main.o: context_prompt.h prompt_names.h prompt_with.h prompt_font.h src-v6/engine/pc_import/episode_runtime.h

# GCC-generated header dependency graph (excluding system headers).
-include $(OBJS:.o=.d)
