CFLAGS ?= -O2 -Wall -Wextra -std=gnu11 -fsanitize=address,undefined
host_test: host_test.c ../source/fix.c
	$(CC) $(CFLAGS) $^ -o $@
clean:
	rm -rf host_test ui_shot sd *.bin *.firm *.ppm *.png
hg_tool: hg_tool.c ../source/hg.c ../source/fix.c
	$(CC) $(CFLAGS) $^ -o $@
