// Connects like the Windows program and reports what arrives. viewer_test <ip> <code> <seconds> [size: 0 full, 1 half, 2 automatic]
#include "../pc/client.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
int main(int c, char **v)
{
	Client k; int secs = atoi(v[3]);
	k.known_code(atoi(v[2]));
	McOptions o{0, 30, 0, (uint8_t)(c > 4 ? atoi(v[4]) : 2), 1, {0,0,0}}; k.options(o);
	if (strcmp(v[1], "find")) k.choose(v[1]);
	k.begin();
	std::vector<int16_t> pcm; double start = now_s(), next = start, said = start;
	while (now_s() - start < secs) {
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
		if (now_s() >= next) { next += .01; int16_t b[960]; k.sound.pull(b, 480); pcm.insert(pcm.end(), b, b + 960); }
		if (now_s() - said > 2) { said = now_s(); McStatus s = k.status();
			printf("phase %d state %d  %.1f/%.1f fps  enc %d ms  q %d  %.0f KB/s  delay %.0f ms  lost %.1f%%  aim %d  allowed %d  sound %.0f ms, %d underruns, %d filled  %s\n", (int)k.phase(), s.state, s.fps10[0]/10., s.fps10[1]/10., s.encode_ms, s.quality,
			       k.kbytes_per_s(), k.delay_ms(), k.loss_pct(), s.target10 / 10, s.rate, k.sound.buffered_ms(), k.sound.underruns.load(), k.sound.filled.load(), k.trouble().c_str()); fflush(stdout); }
	}
	for (int s = 0; s < 2; s++) { std::vector<uint32_t> p(400 * 240); uint32_t n = 0; int w = s ? 320 : 400; if (!k.picture(s, p.data(), n)) { printf("no picture %d\n", s); continue; }
		char f[64]; snprintf(f, sizeof f, "/tmp/view%d.ppm", s); FILE *o = fopen(f, "wb"); fprintf(o, "P6 %d 240 255\n", w); for (int i = 0; i < w * 240; i++) { putc(p[i] >> 16 & 255, o); putc(p[i] >> 8 & 255, o); putc(p[i] & 255, o); } fclose(o); printf("screen %d: %u pictures\n", s, k.pictures[s].load()); }
	FILE *f = fopen("/tmp/view.raw", "wb"); fwrite(pcm.data(), 2, pcm.size(), f); fclose(f);
}
