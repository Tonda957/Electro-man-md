SGDK_IMAGE ?= zerasul/sgdk:latest

LEVEL_ASSETS = res/gfx/level1_map.png res/gfx/level1_tiles.png \
	res/gfx/level1_pal0.png res/gfx/level1_pal2.png \
	res/gfx/jacek.png res/gfx/jacek_pal1.png \
	res/gfx/level1_collision.bin res/gfx/level1_objects.png \
	res/gfx/level1_objects_pal3.png res/gfx/level1_batteries.png \
	res/gfx/level1_decorations.png \
	res/gfx/weapon_shots.png res/gfx/weapon_explosion.png \
	res/gfx/title1.png res/gfx/title2.png \
	res/gfx/loading_row.png res/gfx/loading_sprites.png \
	res/gfx/loading_palette.png \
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
