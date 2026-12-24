CFLAGS ?= -O2 -Wall -Wextra -std=gnu11
host_test: host_test.c ../source/jpeg.c ../source/avi.c ../source/level.c ../source/adpcm.c ../source/dcim.c
	$(CC) $(CFLAGS) -DDCIM='"dcimtest"' $^ -o $@ -lm
clean:
	rm -f host_test *.avi frame0.* *.adpcm
