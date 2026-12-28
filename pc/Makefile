# KvC Mooncast for Windows, one .exe without anything to install. Needs mingw-w64 (posix threads).
P  ?= x86_64-w64-mingw32-
O  := build
all: mooncast.exe
$(O): ; @mkdir -p $@
$(O)/%.o: %.cpp client.h ../common/proto.h | $(O) ; $(P)g++-posix -std=c++17 -O2 -Wall -Wextra -D_WIN32_WINNT=0x0A00 -c $< -o $@
$(O)/strip_dec.o: ../common/strip_dec.c ../common/strip_dec.h ../common/tables.h | $(O) ; $(P)gcc-posix -O3 -c $< -o $@
$(O)/app.o: app.rc app.manifest mooncast.ico | $(O) ; $(P)windres $< $@
mooncast.exe: $(O)/mooncast.o $(O)/client.o $(O)/strip_dec.o $(O)/app.o
	$(P)g++-posix -municode -mwindows -static -s -o $@ $^ -ld2d1 -ldwrite -lwindowscodecs -lole32 -luuid -lavrt -lwinmm -lws2_32 -liphlpapi -lshell32 -lgdi32
clean: ; rm -rf $(O) mooncast.exe
.PHONY: all clean
