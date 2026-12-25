// Stands in for the game in an emulator: same title ID, code and data at the same addresses.
// Shows what the plugin has changed. Contains nothing of the game.
#include <3ds.h>
#include <stdio.h>
#include <string.h>
u32 __ctru_heap_size = 8 * 1024 * 1024, __ctru_linear_heap_size = 52 * 1024 * 1024;
__asm__(".section .text.zpad,\"ax\"\n.global pad\npad: .rept 2097152\n .word 0xE1A0F00E\n .endr\n.text\n");
extern u32 pad[];
#define R(a) (*(volatile u32 *)(a))
int main(void)
{
	gfxInitDefault(); consoleInit(GFX_BOTTOM, NULL);
	FILE *f = NULL;
	bool lin = osConvertVirtToPhys((void *)0x33015210) != 0;
	printf("pad %p linear %d\n", pad, lin);
	R(0x30000158) = 0; R(0x33015210) = 0; R(0x33012850) = 0;
	R(0x08087FF0) = 0xE59D0000;
	for (int t = 0; aptMainLoop(); t++) {
		hidScanInput();
		if (hidKeysDown() & KEY_START) break;
		if (t == 1500) { R(0x33015210) = 1234; R(0x33012850) = 'P'; }         // a save is loaded
		if (t == 1800) { R(0x30000180) = 3; R(0x30000158) = 0x40001; }        // a battle starts
		if (t % 60 == 0) {
			printf("\x1b[4;0Ht=%d version-independent view\nshiny %08lX (EA00001C)\nhatch %08lX %08lX %08lX\n (E59D000C 00704650 EB04320D)\ncrit  %08lX %08lX\n (E59D0000 EBF976E6)\nmoney %lu   \n", t,
			       R(0x320CF0), R(0x5BBE40), R(0x5BBE58), R(0x4AF604), R(0x5BBB90), R(0x08087FF0), R(0x33015210));
			if ((f = fopen("sdmc:/moontest.txt", "a"))) { fprintf(f, "%d shiny %08lX hatch %08lX %08lX %08lX crit %08lX %08lX money %lu\n", t, R(0x320CF0), R(0x5BBE40), R(0x5BBE58), R(0x4AF604), R(0x5BBB90), R(0x08087FF0), R(0x33015210)); fclose(f); }
		}
		gfxFlushBuffers(); gfxSwapBuffers(); gspWaitForVBlank();
	}
	gfxExit();
	return 0;
}
