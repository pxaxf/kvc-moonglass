CC=gcc
CF=-DHOST
driftblade_host: ../source/*.c ../source/*.h plat_host.c
	$(CC) -std=gnu11 -g -O2 -ffast-math -march=native -Wall -Wno-unused-function -Wno-misleading-indentation -Wno-parentheses -Wno-format-truncation $(CF) -o $@ plat_host.c ../source/main_game.c ../source/ui.c ../source/race.c ../source/fight.c ../source/track.c ../source/gfx.c ../source/model.c ../source/audio.c ../source/story.c -lm
