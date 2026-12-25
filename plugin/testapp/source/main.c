// Stands in for the game in an emulator: same title ID, code and data at the same addresses.
// Shows what the plugin has changed. Contains nothing of the game.
#include <3ds.h>
#include <stdio.h>
#include <string.h>
u32 __ctru_heap_size = 8 * 1024 * 1024, __ctru_linear_heap_size = 52 * 1024 * 1024;
// Plugins hook two system call stubs that every game has: "map shared memory" and "register for screen events".
// The start of the code has both, in the instruction order they look for; the rest is filler up to the game's size.
__asm__(".section .text.zpad,\"ax\"\n.global pad\n.global game_register\n"
	"mov r3, #0x10000000\n svc 0x1F\n bx lr\n"
	"game_register: push {r4-r6, lr}\n mov r6, r3\n ldr r5, [sp, #16]\n mrc p15, 0, r3, c13, c0, 3\n add r4, r3, #0x80\n"
	" ldr r3, 1f\n mov r12, #0\n str r1, [r4, #12]\n stmib r4, {r2, r12}\n str r3, [r4]\n ldr r0, [r0]\n svc 0x32\n"
	" ands r1, r0, #0x80000000\n bmi 2f\n ldr r0, [r4, #8]\n str r0, [r5]\n ldr r0, [r4, #16]\n str r0, [r6]\n ldr r0, [r4, #4]\n"
	"2: pop {r4-r6, pc}\n1: .word 0x00130042\n"
	"pad: .rept 2097152\n .word 0xE1A0F00E\n .endr\n.text\n");
Result game_register(Handle *gsp, Handle event, u32 flags, Handle *mem, u32 *thread);
extern u32 pad[];
#define R(a) (*(volatile u32 *)(a))
int main(void)
{
	gfxInitDefault(); consoleInit(GFX_BOTTOM, NULL);
	FILE *f = NULL;
	// register once more, the way games do: this is where the plugin takes its place
	svcSleepThread(500000000LL);
	Handle ev, mem = 0; u32 thread = 9;
	svcCreateEvent(&ev, RESET_ONESHOT);
	Result r = game_register(gspGetSessionHandle(), ev, 1, &mem, &thread);
	printf("register %08lX thread %lu, hooked: %08lX %08lX\n", (u32)r, thread, ((u32 *)game_register)[11], ((u32 *)game_register)[12]);
	bool lin = osConvertVirtToPhys((void *)0x33015210) != 0;
	printf("pad %p linear %d\n", pad, lin);
	R(0x30000158) = 0; R(0x33015210) = 0; R(0x33012850) = 0;
	R(0x08087FF0) = 0xE59D0000;
	for (int t = 0; aptMainLoop(); t++) {
		hidScanInput();
		if (hidKeysDown() & KEY_START) break;
		if (t == 1100) { R(0x33015210) = 1234; R(0x33012850) = 'P'; }         // a save is loaded
		if (t == 1500) { R(0x30000180) = 3; R(0x30000158) = 0x40001; }        // a battle starts
		if (t % 60 == 0) {
			printf("\x1b[4;0Ht=%d version-independent view\nshiny %08lX (EA00001C)\nhatch %08lX %08lX %08lX\n (E59D000C 00704650 EB04320D)\ncrit  %08lX %08lX\n (E59D0000 EBF976E6)\nmoney %lu   \n", t,
			       R(0x320CF0), R(0x5BBE40), R(0x5BBE58), R(0x4AF604), R(0x5BBB90), R(0x08087FF0), R(0x33015210));
			if ((f = fopen("sdmc:/moontest.txt", "a"))) { fprintf(f, "%d shiny %08lX hatch %08lX %08lX %08lX crit %08lX %08lX money %lu\n", t, R(0x320CF0), R(0x5BBE40), R(0x5BBE58), R(0x4AF604), R(0x5BBB90), R(0x08087FF0), R(0x33015210)); fclose(f); }
		}
		gfxFlushBuffers(); gfxSwapBuffers(); svcSleepThread(16000000LL);
	}
	gfxExit();
	return 0;
}
