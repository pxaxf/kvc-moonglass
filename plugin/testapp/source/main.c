// Stands in for the game in an emulator: same title ID, code and data at the same addresses.
// Shows what the plugin has changed. Contains nothing of the game.
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
u32 __ctru_heap_size = 4 * 1024 * 1024, __ctru_linear_heap_size = 64 * 1024 * 1024;     // the party lies far up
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
// The test gives "address value" lines to put in place, and a list of addresses to report.
static u32 A[2000]; static int n;
static u32 dummy;
static void unlock(MemPerm p) { svcControlMemory(&dummy, 0x08000000, 0, 0x200000, MEMOP_PROT, p); }
static void report(const char *name)
{
	FILE *f = fopen(name, "w");
	for (int i = 0; f && i < n; i++) fprintf(f, "%08lX %08lX\n", A[i], R(A[i]));
	if (f) fclose(f);
}
#define PARTY 0x33F7FA44
static void party(const char *name, const char *mode) { FILE *f = fopen(name, mode); if (!f) return; if (*mode == 'r') fread((void *)PARTY, 1, 6 * 0x1E4, f); else fwrite((void *)PARTY, 1, 6 * 0x1E4, f); fclose(f); }
int main(void)
{
	gfxInitDefault(); consoleInit(GFX_BOTTOM, NULL);
	void *keep = malloc(0x200000);                    // battle code will "lie" here
	u32 a, v;
	FILE *f = fopen("sdmc:/moonread.txt", "r");
	while (f && n < 2000 && fscanf(f, "%lx", &a) == 1) A[n++] = a;
	if (f) fclose(f);
	svcSleepThread(500000000LL);
	Handle ev, mem = 0; u32 thread = 9;
	svcCreateEvent(&ev, RESET_ONESHOT);
	game_register(gspGetSessionHandle(), ev, 1, &mem, &thread);
	R(0x30000158) = 0; R(0x33015210) = 0; R(0x33012850) = 0; R(0x33015328) = 0; R(0x33012890) = 0x40;
	f = fopen("sdmc:/moonset.txt", "r");
	while (f && fscanf(f, "%lx %lx", &a, &v) == 2) R(a) = v;
	if (f) fclose(f);
	printf("%p, %d addresses\n", keep, n);
	int downs = 0, frames = 0, as = 0;                 // how often the "game" sees B pressed, and A
	for (int t = 0; aptMainLoop(); t++) {
		hidScanInput();
		frames += !!(hidKeysHeld() & KEY_A); downs += !!(hidKeysDown() & KEY_B); as += !!(hidKeysDown() & KEY_A);
		if (t == 600) { report("sdmc:/moon1.txt"); R(0x33015210) = 1234; R(0x33012850) = 'P'; party("sdmc:/moonparty1.bin", "rb"); }     // a save is loaded
		if (t == 700) { unlock(0); R(0x30000180) = 3; R(0x30000158) = 0x40001; }                  // a battle starts, its memory is locked
		if (t == 900) { unlock(MEMPERM_READ | MEMPERM_WRITE); report("sdmc:/moon2.txt"); f = fopen("sdmc:/moon3.txt", "w"); if (f) { fprintf(f, "A held %d frames, A pressed %d, B pressed %d\n", frames, as, downs); fclose(f); } printf("done\n"); }
		if (t == 960) { party("sdmc:/moonparty2.bin", "rb"); R(0x30000158) = 0; }                // the battle is over, with a little experience
		if (t == 1500) { party("sdmc:/moonparty3.bin", "wb"); printf("party written\n"); }
		if (t % 60 == 0) printf("\x1b[4;0Ht=%d", t);
		gfxFlushBuffers(); gfxSwapBuffers(); svcSleepThread(16000000LL);
	}
	gfxExit();
	return 0;
}
