// The switcher: runs on the DS's second processor once per picture, inside nds-bootstrap's cheat engine.
#include "menu7.h"
#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))
#define SND(c, r) (0x04000400 + 16 * (c) + (r))
#define TONE 0xE3400040u           // square wave, middle, half as loud as possible
#define HOLD 8                     // pictures a combination has to be held: not on the way to L+R+START+SELECT

static uint32_t combo(uint32_t held)              // the third button
{
	if ((held & 0x308) != 0x300) return 0;        // L and R, without START
	uint32_t k = (held >> 4 & 0xF) | (held & 3) << 4 | (held >> 10 & 3) << 6 | (held >> 2 & 1) << 8, n = 1;
	if (!k || k & (k - 1)) return 0;
	while (!(k & 1)) { k >>= 1; n++; }
	return n;
}

static void beep(MenuTable *m)                         // up = on, down = off
{
	if (!m->beep) return;
	uint32_t t = --m->beep;
	if (t == 11)                                  // a channel for square waves that is silent
	{
		uint32_t c = 13;
		while (c >= 8 && R32(SND(c, 0)) >> 31) c--;
		if (c < 8) { m->beep = 0; return; }
		m->channel = c;
	}
	else if (R32(SND(m->channel, 0)) != TONE) { m->beep = 0; return; }         // the game has taken it
	if (t == 11 || t == 5)
	{
		R32(SND(m->channel, 0)) = 0;
		R16(SND(m->channel, 8)) = -((t == 11) == m->rising ? 2380 : 1190);     // 880 and 1760 Hz
		R32(SND(m->channel, 0)) = TONE;
	}
	if (!t) R32(SND(m->channel, 0)) = 0;
}

static void press(MenuTable *m, uint32_t c)
{
	MenuEntry *e = m->entry, *end = e + m->count;
	if (c == C_ALL)
	{
		uint32_t any = 0;
		for (e = m->entry; e < end; e++) any |= e->want;
		for (e = m->entry; e < end; e++) if (any) { e->kept = e->want; e->want = 0; } else e->want = e->kept;
		m->rising = !any;
	}
	else
	{
		while (e < end && (e->combo & 0x7F) != c) e++;
		if (e == end) return;
		m->rising = e->want ^= 1;
		if (e->want && e->group)
			for (MenuEntry *o = m->entry; o < end; o++) if (o != e && o->group == e->group) o->want = 0;
	}
	m->beep = 12;
}

void menu7(MenuTable *m)
{
	const uint32_t held = ~(R16(0x04000130) | (uint32_t)R16(0x04000136) << 10) & 0xFFF, c = combo(held);
	if (c != m->held) { m->held = c; m->frames = 0; }
	if (c && m->frames < HOLD && ++m->frames == HOLD) press(m, c);
	beep(m);

	for (MenuEntry *e = m->entry, *end = e + m->count; e < end; e++)
	{
		const uint32_t *p = (const uint32_t *)((const uint8_t *)m + e->at);
		if (!(e->combo & 0x80)) e->now = e->want;
		if (e->now) e->fade = 60;                 // afterwards the originals go back; then the addresses are left alone
		else if (e->fade) e->fade--;
		uint32_t here = 0;
		while (*p != 0xFFFFFFFF)
		{
			const uint32_t in = R32(p[0]) == p[1] && R32(p[0] + 4) == p[2], keys = p[3] >> 16;
			const uint32_t on = e->now && (!keys || (held & keys));
			here |= in;
			uint32_t n = p[3] & 0xFFFF;
			for (p += 4; n--;)
			{
				volatile uint16_t *to = (volatile uint16_t *)p[0];
				const uint32_t len = p[1];
				const uint16_t *was = (const uint16_t *)(p + 2), *now = was + len, *from = on ? was : now, *into = on ? now : was;
				p += 2 + len;
				if (!in || !e->fade) continue;
				uint32_t x = 0;
				while (x < len && to[x] == from[x]) x++;
				if (x == len) for (x = 0; x < len; x++) to[x] = into[x];
			}
		}
		if (!here) e->now = e->want;
	}
}
