SGDK_IMAGE ?= zerasul/sgdk:latest

LEVEL_ASSETS = res/gfx/level1_map.png res/gfx/level1_tiles.png \
	res/gfx/level1_pal0.png res/gfx/level1_pal2.png \
	res/gfx/jacek.png res/gfx/jacek_pal1.png \
	res/gfx/level1_collision.bin res/gfx/level1_objects.png \
	res/gfx/level1_objects_pal3.png res/gfx/level1_batteries.png \
	res/gfx/weapon_shot_0_right.png res/gfx/weapon_shot_0_left.png \
	res/gfx/weapon_shot_1_right.png res/gfx/weapon_shot_1_left.png \
	res/gfx/weapon_shot_2_right.png res/gfx/weapon_shot_2_left.png \
	res/gfx/weapon_shot_3_right.png res/gfx/weapon_shot_3_left.png \
	res/gfx/level1_objects.bin

.PHONY: all assets clean

all: electroman.md

assets:
	python3 tools/extract_level.py

rom.bin: assets src/main.c Makefile res/resources.res $(LEVEL_ASSETS)
	docker run --rm -v "$(CURDIR):/src" -w /src $(SGDK_IMAGE)
	cp out/rom.bin $@
	cp out/rom.bin electroman.md

electroman.md: rom.bin

clean:
	docker run --rm -v "$(CURDIR):/src" -w /src $(SGDK_IMAGE) clean
	rm -f rom.bin electroman.md
