#include <errno.h>
#include "gallery.h"
#include "media.h"
#include "send.h"
#include "snd.h"
#include "ui.h"
#include <3ds.h>
#include <dirent.h>
#include <malloc.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define MOST   3000
#define DARK   0x18E5
#define PER    UI_TILES

typedef struct { char *path; MediaKind kind; u64 key; Stamp date; } Item;

static Item  *items;
static int    nitems, *shown, nshown, repaired;
static u16   *thumbs;                      // PER pictures of UI_THUMB_W x UI_THUMB_H
static s8     have[PER];                   // 0 not tried, 1 there, -1 none
static bool   paused_by_system;
static Result inside;                      // whether the 3DS's own memory could be opened
#define INSIDE "photo:"

void gallery_pause(void) { paused_by_system = true; snd_stop(); }

static Surface screen(gfxScreen_t s) { return (Surface){ (u16 *)gfxGetFramebuffer(s, GFX_LEFT, NULL, NULL), s == GFX_TOP ? 400 : 320, 0 }; }
static Canvas  canvas(void) { return (Canvas){ screen(GFX_TOP).px, 400, 240 }; }
static void present(gfxScreen_t s)
{
	Surface f = screen(s);
	GSPGPU_FlushDataCache(f.px, f.w * 240 * 2);
	gfxScreenSwapBuffers(s, false);
}
static const char *base(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }

// ------------------------------------------------------------- finding files
static bool file_date(const char *path, Stamp *s)
{
	u64 t = 0;
	const char *n = strrchr(path, '/') + 1;                // Moonglass names its own files by date
	if (sscanf(n, "%4d-%2d-%2d_%2d-%2d-%2d", &s->year, &s->month, &s->day, &s->hour, &s->min, &s->sec) == 6 && stamp_ok(s)) return true;
	if (R_FAILED(archive_getmtime(path, &t))) return false;
	*s = stamp_from_time((s64)t);
	return stamp_ok(s);
}

static void add(const char *path, MediaKind k)
{
	Item *i = &items[nitems];
	memset(i, 0, sizeof *i);
	i->kind = k;
	if (!(i->path = strdup(path))) return;
	bool dated = false;
	if (k == M_VIDEO && !(dated = media_peek(path, &i->date))) {
		// a clip from before 2.4: give it the date on which the file was made
		dated = file_date(path, &i->date);
		if (dated && strncmp(path, INSIDE, 6) && avi_add_date(path, &i->date)) repaired++;
	}
	if (!dated && !file_date(path, &i->date)) memset(&i->date, 0, sizeof i->date);
	i->key = stamp_key(&i->date);
	nitems++;
	if (nitems % 25 == 0) {
		char t[48];
		snprintf(t, sizeof t, "Looking for files: %d", nitems);
		Surface b = screen(GFX_BOTTOM);
		ui_draw_wait(b, t);
		present(GFX_BOTTOM);
	}
}

static bool scan(const char *dir, int depth)
{
	char p[256];
	DIR *d = opendir(dir);
	if (!d) return false;
	for (struct dirent *e; nitems < MOST && (e = readdir(d)); ) {
		MediaKind k;
		if (e->d_name[0] == '.' || strlen(dir) + strlen(e->d_name) + 2 > sizeof p) continue;
		if (snprintf(p, sizeof p, "%s/%s", dir, e->d_name) >= (int)sizeof p) continue;
		if (e->d_type == DT_DIR) { if (depth > 0 && strcasecmp(e->d_name, "private")) scan(p, depth - 1); }   // private: frames, not photos
		else if (media_kind(e->d_name, &k)) add(p, k);
	}
	closedir(d);
	return true;
}

static int newest_first(const void *a, const void *b)
{
	const Item *x = a, *y = b;
	return x->key != y->key ? (x->key < y->key ? 1 : -1) : strcasecmp(y->path, x->path);
}

static void filter(int f)
{
	nshown = 0;
	for (int i = 0; i < nitems; i++) if (!f || (int)items[i].kind == f - 1) shown[nshown++] = i;
	memset(have, 0, sizeof have);
}

static void describe(char *out, size_t cap, const Item *i, int seconds)
{
	static const char *const mon[13] = { "", "Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec" };
	const Stamp *s = &i->date;
	const char *where = strncmp(i->path, INSIDE, 6) ? "" : "3DS memory,  ";
	int n = stamp_ok(s) ? snprintf(out, cap, "%s%d %s %d, %02d:%02d", where, s->day, mon[s->month], s->year, s->hour, s->min) : snprintf(out, cap, "%sNo date", where);
	if (seconds >= 0 && n > 0 && (size_t)n < cap) snprintf(out + n, cap - n, "    %d:%02d", seconds / 60, seconds % 60);
}

// ------------------------------------------------------------ one file, open
static struct { Media *m; bool playing, sound, ended; double from, len; u64 tick; int frame; } pl;

static double pos(void)
{
	if (!pl.playing) return pl.from;
	return pl.from + (pl.sound ? (double)snd_played() / media_rate(pl.m) : (double)(svcGetSystemTick() - pl.tick) / SYSCLOCK_ARM11);
}

static void feed(int least)
{
	static s16 buf[2048 * 2];
	while (snd_room() >= least && snd_room() >= 2048) {
		int n = pl.ended ? 0 : media_sound(pl.m, buf, 2048);
		if (n) snd_write(buf, n);
		if (n < 2048) { pl.ended = true; snd_write(NULL, 2048 - n); }
	}
}

static void halt(void) { pl.from = pos(); snd_stop(); pl.playing = false; }

static void play(double at)
{
	snd_stop();
	pl.from = at < 0 ? 0 : at;
	pl.ended = false;
	pl.sound = media_rate(pl.m) && snd_prepare(media_rate(pl.m), media_channels(pl.m));
	if (pl.sound) { media_seek_sound(pl.m, pl.from); feed(2048); snd_start(); }
	pl.tick = svcGetSystemTick();
	pl.playing = true;
}

static void top_note(const Item *it, const char *why)
{
	Surface t = screen(GFX_TOP);
	ui_draw_cover(t, base(it->path), why);
	present(GFX_TOP);
}

// Shows the QR code and serves the file until B is pressed. False = leave the app.
static bool send_file(const Item *it, const char *info)
{
	SendView v = { .name = base(it->path), .part = -1 };
	SendState st = { 0 };
	ui_draw_wait(screen(GFX_BOTTOM), "Looking for the Wi-Fi");
	present(GFX_BOTTOM);
	const char *why = send_open(it->path, it->kind, &it->date, info);
	if (!why) {
		send_state(&st);
		v.ready = true;
		if (!ui_draw_qr(screen(GFX_TOP), st.url)) why = "The QR code could not be made.";
	}
	if (why) ui_draw_cover(screen(GFX_TOP), "Send to phone", why);
	present(GFX_TOP);
	aptSetSleepAllowed(false);             // a closed lid would end the Wi-Fi
	bool on = true, back = false;
	u64 next_ui = 0;
	char shown_text[64] = "";
	double shown_part = -2;
	while (!back && !paused_by_system && (on = aptMainLoop())) {
		hidScanInput();
		u32 down = hidKeysDown();
		touchPosition tp;
		if (down & KEY_TOUCH) { hidTouchRead(&tp); back = ui_hit_player(tp.px, tp.py, false) == GB_BACK; }
		if (down & (KEY_B | KEY_START | KEY_SELECT)) back = true;
		u64 until = osGetTime() + 12;
		while (osGetTime() < until) if (why || !send_poll()) svcSleepThread(1000000);
		if (osGetTime() >= next_ui) {
			char t[64];
			next_ui = osGetTime() + 500;   // drawing takes time away from sending
			if (!why) send_state(&st);
			v.part = st.phones ? st.part : -1;
			int open = st.phones - st.finished;
			if (why) snprintf(t, sizeof t, "Not connected");
			else if (!st.phones) snprintf(t, sizeof t, "Waiting for a phone");
			else if (!open) snprintf(t, sizeof t, st.phones == 1 ? "Sent. Others can still scan the code." : "Sent to %d phones", st.phones);
			else if (st.phones == 1) snprintf(t, sizeof t, "Sending: %d %%,  %lu KB/s", (int)(100 * st.part), st.rate / 1024);
			else snprintf(t, sizeof t, "%d phones, %d finished,  %lu KB/s", st.phones, st.finished, st.rate / 1024);
			v.status = t;
			if (strcmp(t, shown_text) || fabs(v.part - shown_part) > .004) {
				strcpy(shown_text, t); shown_part = v.part;
				ui_draw_send(screen(GFX_BOTTOM), &v);
				present(GFX_BOTTOM);
			}
		}
	}
	send_close();
	aptSetSleepAllowed(true);
	return on;
}

// A 3D photo is shown in 3D when it is opened; everything else flat.
static int turn;                           // the player's view for tall pictures, kept from file to file
static void show_picture(int frame, bool still)
{
	Canvas l, r;
	if (turn && media_tall(pl.m)) {
		gfxSet3D(false);
		if (media_draw_turned(pl.m, frame, canvas(), DARK, turn, still)) present(GFX_TOP);
		return;
	}
	gfxSet3D(still);
	l = canvas();
	if (!media_draw(pl.m, frame, l, DARK, NULL)) { gfxSet3D(false); return; }
	if (still) {
		r = (Canvas){ (u16 *)gfxGetFramebuffer(GFX_TOP, GFX_RIGHT, NULL, NULL), 400, 240 };
		if (media_draw_right(pl.m, r, DARK)) {
			GSPGPU_FlushDataCache(l.px, 400 * 240 * 2);
			GSPGPU_FlushDataCache(r.px, 400 * 240 * 2);
			gfxScreenSwapBuffers(GFX_TOP, true);
			return;
		}
		gfxSet3D(false);
	}
	present(GFX_TOP);
}

// Returns -1 / +1 for the previous / next file, 0 to go back, -2 to leave the app.
static int view(Item *it)
{
	const char *why = "";
	char info[64];
	memset(&pl, 0, sizeof pl);
	pl.frame = -1;
	pl.m = media_open(it->path, it->kind, &why);
	const bool moving = pl.m && it->kind != M_PICTURE;
	int go = -2;
	if (!pl.m) top_note(it, why);
	else if (it->kind == M_AUDIO) top_note(it, "");
	else if (!media_draw(pl.m, 0, canvas(), DARK, NULL)) { why = "This picture cannot be shown."; top_note(it, why); }
	else show_picture(0, it->kind == M_PICTURE);
	const bool tall = pl.m && !*why && media_tall(pl.m);
	if (pl.m) {
		if (media_date(pl.m, &it->date)) { }
		pl.len = it->kind == M_VIDEO ? media_frames(pl.m) / media_fps(pl.m) : media_seconds(pl.m);
		if (it->kind == M_VIDEO) pl.frame = 0;
	}
	describe(info, sizeof info, it, moving ? media_seconds(pl.m) : -1);
	paused_by_system = false;
	if (moving) play(0);

	u64 next_ui = 0;
	while (aptMainLoop()) {
		if (paused_by_system) { if (pl.playing) halt(); paused_by_system = false; next_ui = 0; }
		hidScanInput();
		u32 down = hidKeysDown(), rep = hidKeysDownRepeat();
		GalleryButton b = GB_NONE;
		touchPosition tp;
		if (down & KEY_TOUCH) { hidTouchRead(&tp); ui_press(tp.px, tp.py); next_ui = 0; b = ui_hit_player(tp.px, tp.py, tall); }
		if (hidKeysUp() & KEY_TOUCH) { ui_press(-1, -1); next_ui = 0; }
		if (down & (KEY_B | KEY_START | KEY_SELECT)) b = GB_BACK;
		if (down & KEY_A) b = GB_PLAY;
		if (down & KEY_X) b = GB_SEND;
		if ((down & KEY_Y) && tall) b = GB_TURN;
		if (down & KEY_L) b = GB_PREV;
		if (down & KEY_R) b = GB_NEXT;
		if (b == GB_BACK) { go = 0; break; }
		if (b == GB_PREV) { go = -1; break; }
		if (b == GB_NEXT) { go = 1; break; }
		if (b == GB_SEND) {
			if (pl.playing) halt();
			gfxSet3D(false);
			if (!send_file(it, info)) break;
			if (!pl.m || it->kind == M_AUDIO || *why) top_note(it, why);
			else show_picture(pl.frame > 0 ? pl.frame : 0, it->kind == M_PICTURE);
			next_ui = 0;
			continue;
		}
		if (b == GB_TURN) { turn = (turn + 1) % 3; show_picture(pl.frame > 0 ? pl.frame : 0, it->kind == M_PICTURE); next_ui = 0; }
		if (moving) {
			double to = -1;
			if (b == GB_PLAY) { if (pl.playing) halt(); else play(pl.from >= pl.len - .05 ? 0 : pl.from); next_ui = 0; }
			if (b == GB_BAR) to = ui_bar_at(tp.px) * pl.len;
			if (rep & (KEY_LEFT | KEY_DOWN)) to = pos() - 5 < 0 ? 0 : pos() - 5;
			if (rep & (KEY_RIGHT | KEY_UP)) to = pos() + 5;
			if (to >= 0) {
				if (to > pl.len) to = pl.len;
				if (pl.playing) play(to); else pl.from = to;
				next_ui = 0;
			}
			if (pl.playing) {
				if (pl.sound && snd_ran_dry()) play(pos());        // the card was too slow
				else if (pl.sound) feed(SND_RING / 4);
				if (pos() >= pl.len) { halt(); pl.from = pl.len; next_ui = 0; }
			}
			if (it->kind == M_VIDEO) {
				int f = (int)(pos() * media_fps(pl.m));
				if (f >= media_frames(pl.m)) f = media_frames(pl.m) - 1;
				if (f != pl.frame) {
					pl.frame = f;
					show_picture(f, false);
				}
			}
		}
		if (osGetTime() >= next_ui) {
			next_ui = osGetTime() + 100;
			PlayerView v = {
				.name = base(it->path), .info = info, .moving = moving, .playing = pl.playing, .tall = tall, .turned = turn != 0, .message_is_error = !pl.m || *why || !osIsHeadsetConnected(),
				.pos = moving ? pos() : 0, .len = pl.len,
				.message = !pl.m || *why ? why : moving && media_rate(pl.m) && !pl.sound && pl.playing ? "The sound could not be started."
				         : moving && osIsHeadsetConnected() ? "Unplug the mic to hear sound" : NULL,
			};
			ui_draw_player(screen(GFX_BOTTOM), &v);
			present(GFX_BOTTOM);
		}
		gspWaitForVBlank();
	}
	snd_stop();
	gfxSet3D(false);
	media_close(pl.m);
	pl.m = NULL;
	return go;
}

// ------------------------------------------------------------------ the grid
static void preview(Item *it)
{
	const char *why = "";
	char info[64];
	Media *m = media_open(it->path, it->kind, &why);
	bool ok = m && it->kind != M_AUDIO && media_draw(m, 0, canvas(), DARK, NULL);
	if (m) media_date(m, &it->date);
	describe(info, sizeof info, it, m && it->kind != M_PICTURE ? media_seconds(m) : -1);
	Surface t = screen(GFX_TOP);
	if (ok) ui_draw_caption(t, base(it->path), info);
	else ui_draw_cover(t, base(it->path), m && it->kind != M_AUDIO ? "This picture cannot be shown." : m ? info : why);
	present(GFX_TOP);
	media_close(m);
}

static void thumb(int slot, const Item *it)
{
	const char *why;
	Canvas c = { thumbs + slot * UI_THUMB_W * UI_THUMB_H, UI_THUMB_W, UI_THUMB_H };
	Media *m = it->kind == M_AUDIO ? NULL : media_open(it->path, it->kind, &why);
	have[slot] = m && media_thumb(m, c, DARK) ? 1 : -1;
	media_close(m);
}

int gallery_run(int turned)
{
	turn = turned;
	int sel = 0, tab = 0, go_to = TAB_VIDEO, from_x = 0, from_y = 0, last_y = 0, seen = -1, idle = 0;
	char msg[64] = "";
	nitems = nshown = repaired = 0;
	inside = -1;
	items = malloc(MOST * sizeof *items);
	shown = malloc(MOST * sizeof *shown);
	thumbs = malloc(PER * UI_THUMB_W * UI_THUMB_H * 2);
	if (!items || !shown || !thumbs) goto out;
	snd_init();

	ui_draw_wait(screen(GFX_BOTTOM), "Looking for files");
	present(GFX_BOTTOM);
	scan("sdmc:/DCIM", 1);
	// The 3DS Camera can also save to the console itself. That memory is only read here.
	inside = archiveMount(ARCHIVE_TWL_PHOTO, fsMakePath(PATH_EMPTY, ""), "photo");
	int before = nitems;
	bool unread = true;
	if (R_FAILED(inside)) snprintf(msg, sizeof msg, "3DS memory cannot be read (%08lX)", (unsigned long)inside);
	else if (!scan(INSIDE, 4)) snprintf(msg, sizeof msg, "3DS memory cannot be read (E%d)", errno);
	else if (unread = false, nitems == before) snprintf(msg, sizeof msg, "No photos in the 3DS memory");
	else snprintf(msg, sizeof msg, "%d from the 3DS memory", nitems - before);
	scan("sdmc:/Moonglass", 1);
	scan("sdmc:/JackCam", 1);
	scan("sdmc:/Music", 4);
	scan("sdmc:", 0);                      // files that lie in no folder
	qsort(items, nitems, sizeof *items, newest_first);
	filter(0);
	static bool told;                      // once is enough, unless something is wrong
	if (told && !unread) *msg = 0;
	told = true;
	if (repaired && !unread) snprintf(msg, sizeof msg, repaired == 1 ? "1 older video now has its date" : "%d older videos now have their date", repaired);
	u64 msg_until = osGetTime() + (unread ? 6000 : 3500), next_ui = 0;

	while (aptMainLoop()) {
		hidScanInput();
		u32 down = hidKeysDown(), rep = hidKeysDownRepeat();
		GalleryButton b = GB_NONE;
		int page = sel / PER, pages = nshown ? (nshown + PER - 1) / PER : 1, was = sel, open = 0;
		touchPosition tp;
		hidTouchRead(&tp);
		if (down & KEY_TOUCH) {
			const int t = ui_hit_tab(tp.px, tp.py, 0);
			if (t >= 0 && t != TAB_GALLERY) { go_to = t; break; }
			from_x = tp.px; from_y = last_y = tp.py;
			ui_press(from_x, from_y);
			next_ui = 0;
		} else if (hidKeysHeld() & KEY_TOUCH) {
			last_y = tp.py;
			if (abs(last_y - from_y) > 12) ui_press(-1, -1);             // a swipe, not a tap
		} else if (hidKeysUp() & KEY_TOUCH) {
			ui_press(-1, -1);
			next_ui = 0;
			if (last_y - from_y < -25) b = GB_NEXT;                      // the list follows the finger
			else if (last_y - from_y > 25) b = GB_PREV;
			else b = ui_hit_gallery(from_x, from_y);
		}
		if (down & KEY_R) break;
		if (down & (KEY_B | KEY_START)) break;
		if (down & KEY_X) b = (GalleryButton)(GB_TAB0 + (tab + 1) % 4);
		if (b >= GB_TAB0 && b < GB_TAB0 + 4) { tab = b - GB_TAB0; filter(tab); sel = 0; seen = -1; idle = 0; next_ui = 0; continue; }
		if (b >= GB_TILE0 && b < GB_TILE0 + PER && page * PER + b - GB_TILE0 < nshown) { sel = page * PER + b - GB_TILE0; open = 1; }
		if (b == GB_PREV && page > 0) sel = (page - 1) * PER;
		if (b == GB_NEXT && page < pages - 1) sel = (page + 1) * PER;
		if (rep & KEY_RIGHT) sel++;
		if (rep & KEY_LEFT) sel--;
		if (rep & KEY_DOWN) sel += 3;
		if ((rep & KEY_UP) && sel >= 3) sel -= 3;
		if (sel >= nshown) sel = nshown - 1;
		if (sel < 0) sel = 0;
		if (down & KEY_A) open = 1;
		while (open && nshown) {
			ui_draw_wait(screen(GFX_BOTTOM), "One moment");
			present(GFX_BOTTOM);
			int go = view(&items[shown[sel]]);
			if (go == -2) goto out;                // the app is being closed
			if (!go) open = 0;
			else if (sel + go >= 0 && sel + go < nshown) sel += go;
			seen = -1; idle = 0; next_ui = 0;
		}
		if (sel / PER != page) memset(have, 0, sizeof have);
		if (sel != was) { idle = 0; next_ui = 0; }
		page = sel / PER;

		// slow things, one at a time, and only while no button is pressed
		if (++idle > 6) {
			if (nshown && seen != sel) { preview(&items[shown[sel]]); seen = sel; }
			else if (!nshown && seen != -2) { ui_draw_cover(screen(GFX_TOP), "Gallery", ""); present(GFX_TOP); seen = -2; }
			else for (int i = 0; i < PER && page * PER + i < nshown; i++)
				if (!have[i]) { thumb(i, &items[shown[page * PER + i]]); next_ui = 0; break; }
		}
		if (osGetTime() >= next_ui) {
			next_ui = osGetTime() + 300;
			GalleryView v = { .sel = sel % PER, .tab = tab, .page = page + 1, .pages = nshown ? (nshown + PER - 1) / PER : 1,
			                  .message = *msg && osGetTime() < msg_until ? msg : NULL };
			static char label[PER][40];
			for (int i = 0; i < PER && page * PER + i < nshown; i++) {
				const Item *it = &items[shown[page * PER + i]];
				if (it->kind == M_AUDIO || !stamp_ok(&it->date)) snprintf(label[i], sizeof label[i], "%.39s", base(it->path));
				else snprintf(label[i], sizeof label[i], "%02d.%02d.  %02d:%02d", it->date.day, it->date.month, it->date.hour, it->date.min);
				v.tile[i] = (Tile){ .there = true, .label = label[i], .kind = it->kind,
				                    .thumb = have[i] > 0 ? thumbs + i * UI_THUMB_W * UI_THUMB_H : NULL };
			}
			ui_draw_gallery(screen(GFX_BOTTOM), &v);
			present(GFX_BOTTOM);
		}
		gspWaitForVBlank();
	}
out:
	if (R_SUCCEEDED(inside)) archiveUnmount("photo");
	snd_exit();
	for (int i = 0; items && i < nitems; i++) free(items[i].path);
	free(items); free(shown); free(thumbs);
	items = NULL; shown = NULL; thumbs = NULL;
	ui_press(-1, -1);
	return go_to;
}
