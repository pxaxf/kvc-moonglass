CFLAGS ?= -O2 -Wall -Wextra -std=gnu11 -fwrapv
host_test: host_test.c ../source/jpeg.c ../source/avi.c ../source/level.c ../source/adpcm.c ../source/dcim.c ../source/stamp.c ../source/seal.c ../source/jpegdec.c ../source/media.c ../source/mpo.c ../source/view.c
	$(CC) $(CFLAGS) -DDCIM='"dcimtest"' $^ -o $@ -lm
clean:
	rm -f host_test *.avi frame0.* *.adpcm
