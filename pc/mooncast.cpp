// KvC Mooncast for Windows: the window. Drawn with Direct2D.
#define UNICODE
#define _UNICODE
#define NOMINMAX
#include <winsock2.h>
#include <windows.h>
#include <windowsx.h>
#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>
#include <wincodec.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <avrt.h>
#include <shellapi.h>
#include <shlobj.h>
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <string>
#include <vector>
#include "client.h"

using std::wstring;
#define WM_NEWS (WM_APP + 1)
template <class T> static void drop(T *&p) { if (p) p->Release(); p = nullptr; }
static wstring wide(const std::string &s) { return wstring(s.begin(), s.end()); }
template <class... A> static wstring fmt(const wchar_t *f, A... a) { wchar_t b[256]; swprintf(b, 256, f, a...); return b; }

// ================================================================== settings
enum { L_STACK, L_SIDE, L_BIG, L_TOP, L_BOTTOM, L_COUNT };
static const wchar_t *const layout_name[] = { L"Both screens", L"Side by side", L"Big top screen", L"Top screen only", L"Bottom screen only" };
enum { B_BLACK, B_ICE, B_GREEN, B_COUNT };
static const wchar_t *const size_name[] = { L"Always sharp", L"Always fast", L"Automatic size" };      // as in McOptions.half
static const wchar_t *const back_name[] = { L"Black", L"Ice blue", L"Green (to cut out in OBS)" };
static struct {
	int layout = L_STACK, smooth = 0, size = 2, quality = 0, fps = 30, volume = 80, mute = 0, top = 0, back = B_BLACK, code = 0;
	int x = CW_USEDEFAULT, y = CW_USEDEFAULT, w = 0, h = 0;
} set;
static const struct { const wchar_t *key; int *v; } fields[] = {
	{L"layout", &set.layout}, {L"smooth", &set.smooth}, {L"size", &set.size}, {L"quality", &set.quality}, {L"fps", &set.fps}, {L"volume", &set.volume},
	{L"mute", &set.mute}, {L"ontop", &set.top}, {L"background", &set.back}, {L"code", &set.code}, {L"x", &set.x}, {L"y", &set.y}, {L"w", &set.w}, {L"h", &set.h} };
static wstring ini;
static void load_settings()
{
	wchar_t p[MAX_PATH];
	if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p))) return;
	ini = wstring(p) + L"\\KvC Mooncast";
	CreateDirectoryW(ini.c_str(), nullptr);
	ini += L"\\settings.ini";
	for (auto &f : fields) *f.v = GetPrivateProfileIntW(L"mooncast", f.key, *f.v, ini.c_str());
	set.layout = std::clamp(set.layout, 0, L_COUNT - 1); set.back = std::clamp(set.back, 0, B_COUNT - 1); set.volume = std::clamp(set.volume, 0, 100);
	set.size = std::clamp(set.size, 0, 2);
	if (set.fps != 20 && set.fps != 60) set.fps = 30;
}
static void save_settings() { for (auto &f : fields) WritePrivateProfileStringW(L"mooncast", f.key, std::to_wstring(*f.v).c_str(), ini.c_str()); }

// ===================================================================== state
static HWND win;
static Client client;
static ID2D1Factory *d2d;
static IDWriteFactory *dw;
static ID2D1HwndRenderTarget *rt;
static ID2D1SolidColorBrush *brush;
static IDWriteTextFormat *f_small, *f_mid, *f_big, *f_huge;
static struct Pic { int w, h, k; std::vector<uint32_t> px, scaled; uint32_t serial; ID2D1Bitmap *bmp; bool fresh; } pic[2] = {
	{ 400, 240, 0, std::vector<uint32_t>(400 * 240), {}, 0, nullptr, false }, { 320, 240, 0, std::vector<uint32_t>(320 * 240), {}, 0, nullptr, false } };
static float dpi = 1;
static bool full, tracking, drag_volume;
static WINDOWPLACEMENT before_full = { sizeof(WINDOWPLACEMENT), 0, 0, {}, {}, {} };
static double bar_until, toast_until, last_move;
static float bar_a;                                  // how visible the bar is, 0..1
static wstring toast, typed, address;                // typed: digits of the code; address: typed IP
static bool typing_address;
static int hot = -1;
static POINT mouse = { -1, -1 };
struct Hit { D2D1_RECT_F r; int id; };
static std::vector<Hit> hits;
enum { H_LAYOUT = 1, H_PICTURE, H_PHOTO, H_FULL, H_MORE, H_VOLUME, H_MUTE, H_ADDRESS, H_CONNECT, H_FOUND = 100 };

static void redraw() { InvalidateRect(win, nullptr, FALSE); }
static void say(const wstring &s) { toast = s; toast_until = now_s() + 3; redraw(); }

static void send_options()
{
	McOptions o{};
	o.screens = set.layout == L_TOP ? 1 : set.layout == L_BOTTOM ? 2 : 0;
	o.fps = (uint8_t)set.fps; o.quality = (uint8_t)set.quality; o.half = (uint8_t)set.size; o.audio = 1;
	client.options(o);
}

// ===================================================================== sound
#ifndef AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM
#define AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM 0x80000000
#endif
#ifndef AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY
#define AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY 0x08000000
#endif
static wstring device_id(IMMDevice *d) { LPWSTR s = nullptr; wstring r; if (d && SUCCEEDED(d->GetId(&s)) && s) { r = s; CoTaskMemFree(s); } return r; }

// Plays until the device goes away or another one becomes the standard device.
static void play(IMMDeviceEnumerator *all, IMMDevice *dev, HANDLE ev)
{
	IAudioClient *c = nullptr; IAudioRenderClient *r = nullptr;
	WAVEFORMATEX f = { WAVE_FORMAT_PCM, 2, 48000, 192000, 4, 16, 0 };
	UINT32 room = 0;
	const wstring id = device_id(dev);
	if (SUCCEEDED(dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void **)&c)) &&
	    SUCCEEDED(c->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 250000, 0, &f, nullptr)) &&
	    SUCCEEDED(c->SetEventHandle(ev)) && SUCCEEDED(c->GetBufferSize(&room)) && SUCCEEDED(c->GetService(__uuidof(IAudioRenderClient), (void **)&r)) && SUCCEEDED(c->Start())) {
		double gain = 0, looked = now_s();
		const UINT32 fill = std::min<UINT32>(room, 1200);        // at most 25 ms ahead
		for (;;) {
			WaitForSingleObject(ev, 100);
			UINT32 used = 0; BYTE *p = nullptr;
			if (FAILED(c->GetCurrentPadding(&used))) break;
			if (used < fill) {
				const UINT32 n = fill - used;
				if (FAILED(r->GetBuffer(n, &p))) break;
				auto *o = (int16_t *)p;
				client.sound.pull(o, (int)n);
				const double want = set.mute ? 0 : std::pow(set.volume / 100., 2);
				for (UINT32 i = 0; i < n; i++) { gain += (want - gain) * .004; o[2 * i] = (int16_t)(o[2 * i] * gain); o[2 * i + 1] = (int16_t)(o[2 * i + 1] * gain); }
				if (FAILED(r->ReleaseBuffer(n, 0))) break;
			}
			if (now_s() - looked > 2) {
				looked = now_s();
				IMMDevice *now = nullptr;
				all->GetDefaultAudioEndpoint(eRender, eConsole, &now);
				const bool other = now && device_id(now) != id;
				drop(now);
				if (other) break;
			}
		}
		c->Stop();
	}
	drop(r); drop(c);
}

static DWORD WINAPI sound_thread(void *)
{
	CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	DWORD task = 0;
	AvSetMmThreadCharacteristicsW(L"Pro Audio", &task);
	HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
	IMMDeviceEnumerator *all = nullptr;
	CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void **)&all);
	for (; all; Sleep(500)) {
		IMMDevice *dev = nullptr;
		if (SUCCEEDED(all->GetDefaultAudioEndpoint(eRender, eConsole, &dev)) && dev) play(all, dev, ev);
		drop(dev);
	}
	return 0;
}

// =================================================================== drawing
typedef D2D1_RECT_F R;
static R rect(float x, float y, float w, float h) { return D2D1::RectF(x, y, x + w, y + h); }
static bool inside(const R &r, float x, float y) { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; }
static D2D1_COLOR_F rgb(uint32_t c, float a = 1) { return D2D1::ColorF(c, a); }
static const uint32_t TEXT = 0x18324E, DIM = 0x3A5C7C, DEEP = 0x2C74B4, ICE = 0x60ACE2, WINE = 0x8E1430;

static ID2D1SolidColorBrush *ink(uint32_t c, float a = 1) { brush->SetColor(rgb(c, a)); return brush; }
enum { LEFT, MIDDLE, RIGHT };
static void text(const R &r, const wstring &s, IDWriteTextFormat *f, uint32_t c, float a = 1, int align = LEFT, bool wrap = false)
{
	f->SetTextAlignment(align == MIDDLE ? DWRITE_TEXT_ALIGNMENT_CENTER : align == RIGHT ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);
	f->SetParagraphAlignment(wrap ? DWRITE_PARAGRAPH_ALIGNMENT_NEAR : DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
	f->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
	rt->DrawTextW(s.c_str(), (UINT32)s.size(), f, r, ink(c, a), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}
static ID2D1LinearGradientBrush *shade(float y0, float y1, D2D1_COLOR_F a, D2D1_COLOR_F b)
{
	D2D1_GRADIENT_STOP s[2] = { { 0, a }, { 1, b } };
	ID2D1GradientStopCollection *c = nullptr;
	ID2D1LinearGradientBrush *g = nullptr;
	if (SUCCEEDED(rt->CreateGradientStopCollection(s, 2, &c))) { rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, y0), D2D1::Point2F(0, y1)), c, &g); c->Release(); }
	return g;
}
// A pane of glass: what is behind it shines through, a bright rim, a soft shadow below.
static void glass(const R &r, float rad, float a = 1, uint32_t tint = 0xFFFFFF, float top = .72f, float bottom = .46f)
{
	D2D1_ROUNDED_RECT o = { D2D1::RectF(r.left, r.top + 2, r.right, r.bottom + 3), rad, rad }, m = { r, rad, rad };
	D2D1_ROUNDED_RECT in = { D2D1::RectF(r.left + 1, r.top + 1, r.right - 1, r.bottom - 1), rad - 1, rad - 1 };
	rt->FillRoundedRectangle(o, ink(0x28507A, .12f * a));
	rt->FillRoundedRectangle(m, ink(tint, bottom * a));
	rt->PushAxisAlignedClip(D2D1::RectF(r.left, r.top, r.right, r.top + (r.bottom - r.top) * .5f), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
	rt->FillRoundedRectangle(m, ink(tint, (top - bottom) * .55f * a));
	rt->PopAxisAlignedClip();
	rt->DrawRoundedRectangle(in, ink(0xFFFFFF, .75f * a), 1.2f);
}
static void circle(float x, float y, float r, uint32_t c, float a = 1) { rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), r, r), ink(c, a)); }

// The logo: a crescent, and waves going out from it.
static void shape(const std::vector<D2D1_POINT_2F> &p, bool fill, float width)
{
	ID2D1PathGeometry *g = nullptr; ID2D1GeometrySink *s = nullptr;
	if (p.size() < 2 || FAILED(d2d->CreatePathGeometry(&g))) return;
	if (SUCCEEDED(g->Open(&s))) {
		s->BeginFigure(p[0], fill ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
		for (size_t i = 1; i < p.size(); i++) s->AddLine(p[i]);
		s->EndFigure(fill ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
		s->Close(); s->Release();
		if (fill) rt->FillGeometry(g, brush); else rt->DrawGeometry(g, brush, width);
	}
	g->Release();
}
static void logo(float x, float y, float r, uint32_t c, float a = 1)
{
	const float pi = 3.14159265f, x2 = x + r * .40f, r2 = r * .80f;       // the second circle cuts the crescent out
	const float d = r * .40f, cx = (r * r - r2 * r2 + d * d) / (2 * d), t = std::acos(cx / r), u = std::acos((cx - d) / r2);
	std::vector<D2D1_POINT_2F> p;
	for (int i = 0; i <= 60; i++) { float k = t + (2 * pi - 2 * t) * i / 60; p.push_back(D2D1::Point2F(x + r * std::cos(k), y + r * std::sin(k))); }
	for (int i = 0; i <= 60; i++) { float k = 2 * pi - u - (2 * pi - 2 * u) * i / 60; p.push_back(D2D1::Point2F(x2 + r2 * std::cos(k), y + r2 * std::sin(k))); }
	ink(c, a);
	shape(p, true, 0);
	const float ox = x + r * .10f;
	rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ox, y), r * .115f, r * .115f), brush);
	for (int i = 0; i < 2; i++) {
		p.clear();
		float k = r * (.40f + i * .30f);
		for (int n = -10; n <= 10; n++) p.push_back(D2D1::Point2F(ox + k * std::cos(n * .075f), y + k * std::sin(n * .075f)));
		shape(p, false, r * .115f);
	}
}

static void sky(float w, float h)
{
	if (auto *g = shade(0, h, rgb(0xE4F0F9), rgb(0x9CC6E4))) { rt->FillRectangle(rect(0, 0, w, h), g); g->Release(); }
	float r = std::min(w, h) * .17f, x = w - r * 1.25f, y = r * 1.2f;
	for (int i = 14; i > 0; i--) circle(x, y, r * (1 + i * i * .009f), 0xFFFFFF, .05f);
	circle(x, y, r, 0xF9FCFE);
	static const float sea[][3] = { {-.32f,-.10f,.30f}, {-.12f,-.34f,.20f}, {.10f,-.10f,.22f}, {-.20f,.26f,.24f}, {.34f,.22f,.13f} };
	for (auto &q : sea) for (int i = 3; i > 0; i--) circle(x + q[0] * r, y + q[1] * r, q[2] * r * i / 3, 0xD4E4F0, .16f);
}

static void button(int id, const R &r, const wstring &t, float a = 1, bool strong = false)
{
	bool h = hot == id;
	glass(r, 10, a, strong ? DEEP : 0xFFFFFF, strong ? (h ? 1.f : .92f) : (h ? .95f : .70f), strong ? .85f : (h ? .80f : .44f));
	text(r, t, f_small, strong ? 0xFFFFFF : TEXT, a, MIDDLE);
	hits.push_back({ r, id });
}

// Where each screen goes: both rectangles in units of 3DS pixels, then scaled to fit.
static void place(float w, float h, R out[2], bool on[2])
{
	static const float t[L_COUNT][10] = {            // w, h, then x y scale of the top one, x y scale of the bottom one
		{ 400, 480, 0, 0, 1, 40, 240, 1 }, { 720, 240, 0, 0, 1, 400, 0, 1 }, { 560, 240, 0, 0, 1, 400, 120, .5f }, { 400, 240, 0, 0, 1, 0, 0, 0 }, { 320, 240, 0, 0, 0, 0, 0, 1 } };
	const float *l = t[set.layout];
	float pw = w * dpi, ph = h * dpi, k = std::min(pw / l[0], ph / l[1]);
	if (!set.smooth && k > 1 && k - std::floor(k) < .06f) k = std::floor(k);        // whole pixels if it almost fits
	float x = std::floor((pw - l[0] * k) / 2), y = std::floor((ph - l[1] * k) / 2);
	for (int s = 0; s < 2; s++) {
		const float *p = l + 2 + s * 3;
		on[s] = p[2] > 0;
		out[s] = rect((x + p[0] * k) / dpi, (y + p[1] * k) / dpi, pic[s].w * p[2] * k / dpi, 240 * p[2] * k / dpi);
	}
}

static void draw_screen(int s, const R &r)
{
	Pic &p = pic[s];
	if (client.picture(s, p.px.data(), p.serial)) p.fresh = true;
	if (!p.serial) return;
	// Crisp pixels at any size: enlarge by a whole number first, then fit that smoothly.
	float scale = (r.right - r.left) * dpi / p.w;
	int k = set.smooth || client.half_now(s) ? 1 : std::clamp((int)std::ceil(scale - .01f), 1, 5);
	if (!p.bmp || p.k != k) {
		drop(p.bmp);
		p.k = k; p.fresh = true;
		rt->CreateBitmap(D2D1::SizeU(p.w * k, p.h * k), D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE)), &p.bmp);
	}
	if (!p.bmp) return;
	if (p.fresh) {
		const uint32_t *from = p.px.data();
		if (k > 1) {
			p.scaled.resize((size_t)p.w * p.h * k * k);
			for (int y = 0; y < p.h; y++) {
				uint32_t *o = &p.scaled[(size_t)y * k * p.w * k], *line = o;
				for (int x = 0; x < p.w; x++) for (int i = 0; i < k; i++) *o++ = p.px[y * p.w + x];
				for (int i = 1; i < k; i++) memcpy(line + (size_t)i * p.w * k, line, (size_t)p.w * k * 4);
			}
			from = p.scaled.data();
		}
		p.bmp->CopyFromMemory(nullptr, from, p.w * k * 4);
		p.fresh = false;
	}
	rt->DrawBitmap(p.bmp, r, 1, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
}

static void draw_stream(float w, float h)
{
	static const uint32_t back[] = { 0x000000, 0xBCD8EC, 0x00FF00 };
	rt->Clear(rgb(back[set.back]));
	R r[2]; bool on[2];
	place(w, h, r, on);
	for (int s = 0; s < 2; s++) if (on[s]) draw_screen(s, r[s]);

	McStatus st = client.status();
	const wchar_t *note = st.state == ST_LID ? L"The 3DS is closed" : st.state == ST_APPLET ? L"Paused: the 3DS needs its memory for this menu"
	                    : st.state == ST_MEMORY ? L"This game leaves no memory for streaming on an older 3DS" : st.state == ST_NO_PICTURE ? L"This program's picture cannot be read"
	                    : st.state == ST_STARTING && !pic[0].serial && !pic[1].serial ? L"Waiting for the first picture..." : nullptr;
	if (note) { R q = rect(w / 2 - 210, h / 2 - 24, 420, 48); glass(q, 16, 1, 0xFFFFFF, .92f, .82f); text(q, note, f_mid, TEXT, 1, MIDDLE); }

	if (bar_a > .01f) {
		float a = bar_a, bw = std::min(w - 24, 690.f), x = (w - bw) / 2, y = h - 66;
		R bar = rect(x, y, bw, 52);
		glass(bar, 18, a, 0xE8F3FB, .90f, .80f);
		struct { int id; float w; wstring t; } b[] = { { H_LAYOUT, 1.25f, layout_name[set.layout] }, { H_PICTURE, 1.0f, size_name[set.size] }, { H_PHOTO, .72f, L"Screenshot" }, { H_FULL, .72f, full ? L"Window" : L"Full screen" }, { H_MORE, .5f, L"More" } };
		float vol = bw > 560 ? 128.f : 0, unit = (bw - 16 - vol - 5 * 6) / 4.19f, cx = x + 8;
		for (auto &i : b) { R q = rect(cx, y + 9, i.w * unit, 34); button(i.id, q, i.t, a); cx += i.w * unit + 6; }
		if (vol) {
			R m = rect(cx, y + 9, 30, 34), v = rect(cx + 34, y + 9, vol - 40, 34);
			float sx = m.left + 9, sy = y + 26;
			rt->FillRectangle(rect(sx, sy - 3, 5, 6), ink(TEXT, a));
			for (int i = 0; i < 5; i++) rt->FillRectangle(rect(sx + 4 + i, sy - 3 - i, 1.2f, 6 + 2.f * i), ink(TEXT, a));
			if (set.mute) rt->DrawLine(D2D1::Point2F(sx + 12, sy - 4), D2D1::Point2F(sx + 19, sy + 4), ink(WINE, a), 2), rt->DrawLine(D2D1::Point2F(sx + 19, sy - 4), D2D1::Point2F(sx + 12, sy + 4), ink(WINE, a), 2);
			else rt->DrawLine(D2D1::Point2F(sx + 13, sy - 4), D2D1::Point2F(sx + 13, sy + 4), ink(TEXT, a), 1.6f), rt->DrawLine(D2D1::Point2F(sx + 17, sy - 6), D2D1::Point2F(sx + 17, sy + 6), ink(TEXT, a), 1.6f);
			float at = v.left + (v.right - v.left) * set.volume / 100;
			rt->FillRoundedRectangle({ rect(v.left, sy - 2.5f, v.right - v.left, 5), 2.5f, 2.5f }, ink(0x9CBCD6, a));
			rt->FillRoundedRectangle({ D2D1::RectF(v.left, sy - 2.5f, at, sy + 2.5f), 2.5f, 2.5f }, ink(set.mute ? DIM : DEEP, a));
			circle(at, sy, 7, 0xFFFFFF, a); circle(at, sy, 4.5f, set.mute ? DIM : DEEP, a);
			hits.push_back({ m, H_MUTE }); hits.push_back({ v, H_VOLUME });
		}
		int f0 = st.fps10[0], f1 = st.fps10[1];
		wstring t = set.layout == L_BOTTOM ? fmt(L"%d fps", (f1 + 5) / 10) : set.layout == L_TOP ? fmt(L"%d fps", (f0 + 5) / 10) : fmt(L"%d + %d fps", (f0 + 5) / 10, (f1 + 5) / 10);
		t += fmt(L"     Delay %.0f ms     %.0f KB/s     Battery %d of 5", client.delay_ms(), client.kbytes_per_s(), st.battery);
		if (client.loss_pct() >= 1) t += fmt(L"     Lost %.0f %%", client.loss_pct());
		R q = rect(12, 12, std::min(w - 24, client.loss_pct() >= 1 ? 440.f : 370.f), 30);
		glass(q, 12, a, 0xE8F3FB, .90f, .80f);
		text(q, t, f_small, TEXT, a, MIDDLE);
	}
}

// Once a 3DS is known, its address stays off the screen: somebody may be watching a stream of this window.
static wstring named(const std::string &ip) { return set.code ? L"Your 3DS" : L"3DS at " + wide(ip); }

static void draw_start(float w, float h)
{
	sky(w, h);
	float pw = std::min(w - 40, 500.f), x = (w - pw) / 2, y = std::max(24.f, h / 2 - 235);
	logo(x + 34, y + 36, 27, DEEP);
	text(rect(x + 78, y, pw - 78, 44), L"KvC Mooncast", f_huge, TEXT);
	text(rect(x + 80, y + 42, pw - 78, 24), L"Your 3DS on this PC, over Wi-Fi", f_small, DIM);
	y += 88;
	const Phase ph = client.phase();
	const R p = rect(x, y, pw, 330);
	glass(p, 22);
	float l = x + 26, iw = pw - 52;

	if (ph == Phase::NeedCode) {
		text(rect(l, y + 20, iw, 34), L"Enter the code from the 3DS", f_big, TEXT, 1, MIDDLE);
		text(rect(l, y + 56, iw, 24), L"The Mooncast app shows it on the lower screen. Only needed once.", f_small, DIM, 1, MIDDLE);
		for (int i = 0; i < 4; i++) {
			R b = rect(x + pw / 2 - 134 + i * 70.f, y + 104, 58, 72);
			bool next = i == (int)typed.size();
			glass(b, 14, 1, 0xFFFFFF, .95f, .80f);
			if (next) rt->DrawRoundedRectangle({ b, 14, 14 }, ink(DEEP), 2);
			if (i < (int)typed.size()) text(b, wstring(1, typed[i]), f_huge, TEXT, 1, MIDDLE);
		}
		if (client.code_was_wrong()) text(rect(l, y + 192, iw, 24), L"That code was not right. Please try again.", f_mid, WINE, 1, MIDDLE);
		text(rect(l, y + 286, iw, 24), named(client.peer()), f_small, DIM, 1, MIDDLE);
		return;
	}
	auto list = client.found();
	if (ph == Phase::Connecting) {
		text(rect(l, y + 100, iw, 34), L"Connecting...", f_big, TEXT, 1, MIDDLE);
		text(rect(l, y + 138, iw, 24), named(client.peer()), f_small, DIM, 1, MIDDLE);
		return;
	}
	text(rect(l, y + 18, iw, 34), list.empty() ? L"Looking for your 3DS..." : L"Found", f_big, TEXT);
	float at = y + 60;
	if (list.empty()) {
		static const wchar_t *const step[] = { L"Open KvC Mooncast on the 3DS and switch it on.", L"3DS and PC must be in the same network.", L"Then start any game. This window shows it by itself." };
		for (int i = 0; i < 3; i++, at += 32) {
			circle(l + 11, at + 14, 11, DEEP); text(rect(l, at + 3, 22, 22), std::to_wstring(i + 1), f_small, 0xFFFFFF, 1, MIDDLE);
			text(rect(l + 34, at, iw - 34, 28), step[i], f_mid, TEXT);
		}
	} else for (size_t i = 0; i < list.size() && i < 2; i++, at += 50) {
		R b = rect(l, at, iw, 42);
		button(H_FOUND + (int)i, b, L"", 1);
		text(rect(l + 16, at, iw - 32, 42), set.code && list.size() == 1 ? wstring(L"Your 3DS") : wstring(list[i].new3ds ? L"New 3DS" : L"3DS") + L" at " + wide(list[i].ip), f_mid, TEXT);
		text(rect(l + 16, at, iw - 32, 42), list[i].busy ? L"in use" : L"Connect", f_small, DEEP, 1, RIGHT);
	}
	std::string why = client.trouble();
	if (!why.empty() && why != "wrong code") text(rect(l, y + 172, iw, 40), wide(why), f_small, WINE, 1, LEFT, true);
	at = y + 220;
	rt->FillRectangle(rect(l, at, iw, 1), ink(DEEP, .25f));
	text(rect(l, at + 10, iw, 24), L"Not found? Type the address that the 3DS shows:", f_small, DIM);
	R e = rect(l, at + 40, iw - 118, 40);
	glass(e, 10, 1, 0xFFFFFF, .95f, .85f);
	if (typing_address) rt->DrawRoundedRectangle({ e, 10, 10 }, ink(DEEP), 2);
	text(rect(e.left + 14, e.top, iw - 146, 40), address.empty() && !typing_address ? L"192.168.1.23" : address + (typing_address && std::fmod(now_s(), 1) < .5 ? L"|" : L""), f_mid, address.empty() && !typing_address ? 0x8FA9C0 : TEXT);
	hits.push_back({ e, H_ADDRESS });
	button(H_CONNECT, rect(l + iw - 108, at + 40, 108, 40), L"Connect", 1, true);
}

static bool make_target()
{
	if (rt) return true;
	RECT c; GetClientRect(win, &c);
	if (FAILED(d2d->CreateHwndRenderTarget(D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(), 96 * dpi, 96 * dpi),
	                                       D2D1::HwndRenderTargetProperties(win, D2D1::SizeU(c.right, c.bottom), D2D1_PRESENT_OPTIONS_IMMEDIATELY), &rt))) return false;
	rt->CreateSolidColorBrush(rgb(0), &brush);
	return true;
}
static void lose_target() { for (auto &p : pic) { drop(p.bmp); p.fresh = true; } drop(brush); drop(rt); }

static void paint()
{
	if (!make_target()) return;
	D2D1_SIZE_F z = rt->GetSize();
	hits.clear();
	rt->BeginDraw();
	rt->SetTransform(D2D1::Matrix3x2F::Identity());
	if (client.phase() == Phase::Streaming) draw_stream(z.width, z.height); else draw_start(z.width, z.height);
	if (now_s() < toast_until) { R q = rect(z.width / 2 - 200, 54, 400, 40); glass(q, 14, 1, 0xFFFFFF, .94f, .86f); text(q, toast, f_mid, TEXT, 1, MIDDLE); }
	if (rt->EndDraw() == (HRESULT)D2DERR_RECREATE_TARGET) { lose_target(); redraw(); }
}

// =================================================================== actions
static void go_full(bool yes)
{
	if (yes == full) return;
	full = yes;
	LONG st = GetWindowLongW(win, GWL_STYLE);
	if (yes) {
		MONITORINFO mi = { sizeof mi, {}, {}, 0 };
		GetWindowPlacement(win, &before_full);
		GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &mi);
		SetWindowLongW(win, GWL_STYLE, st & ~WS_OVERLAPPEDWINDOW);
		SetWindowPos(win, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
	} else {
		SetWindowLongW(win, GWL_STYLE, st | WS_OVERLAPPEDWINDOW);
		SetWindowPlacement(win, &before_full);
		SetWindowPos(win, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
	}
}

static bool write_png(const wstring &path, const std::vector<uint32_t> &px, int w, int h)
{
	IWICImagingFactory *f = nullptr; IWICStream *s = nullptr; IWICBitmapEncoder *e = nullptr; IWICBitmapFrameEncode *fr = nullptr;
	WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
	bool ok = SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void **)&f))
	       && SUCCEEDED(f->CreateStream(&s)) && SUCCEEDED(s->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) && SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e))
	       && SUCCEEDED(e->Initialize(s, WICBitmapEncoderNoCache)) && SUCCEEDED(e->CreateNewFrame(&fr, nullptr)) && SUCCEEDED(fr->Initialize(nullptr)) && SUCCEEDED(fr->SetSize(w, h))
	       && SUCCEEDED(fr->SetPixelFormat(&pf)) && SUCCEEDED(fr->WritePixels(h, w * 4, w * h * 4, (BYTE *)px.data())) && SUCCEEDED(fr->Commit()) && SUCCEEDED(e->Commit());
	drop(fr); drop(e); drop(s); drop(f);
	return ok;
}

static void screenshot()
{
	if (client.phase() != Phase::Streaming || (!pic[0].serial && !pic[1].serial)) return;
	bool t = set.layout != L_BOTTOM, b = set.layout != L_TOP;
	int w = t ? 400 : 320, h = t && b ? 480 : 240;
	std::vector<uint32_t> o((size_t)w * h, 0xFF000000u);
	if (t) memcpy(o.data(), pic[0].px.data(), 400 * 240 * 4);
	if (b) for (int y = 0; y < 240; y++) memcpy(&o[(size_t)(y + (t ? 240 : 0)) * w + (t ? 40 : 0)], &pic[1].px[y * 320], 320 * 4);
	wchar_t p[MAX_PATH];
	if (FAILED(SHGetFolderPathW(nullptr, CSIDL_MYPICTURES | CSIDL_FLAG_CREATE, nullptr, 0, p))) { say(L"The Pictures folder was not found"); return; }
	wstring dir = wstring(p) + L"\\KvC Mooncast";
	CreateDirectoryW(dir.c_str(), nullptr);
	SYSTEMTIME n; GetLocalTime(&n);
	wstring f = dir + fmt(L"\\%04d-%02d-%02d %02d-%02d-%02d-%03d.png", n.wYear, n.wMonth, n.wDay, n.wHour, n.wMinute, n.wSecond, n.wMilliseconds);
	say(write_png(f, o, w, h) ? L"Saved in Pictures \\ KvC Mooncast" : L"The screenshot could not be saved");
}

static void set_top(bool yes) { set.top = yes; SetWindowPos(win, yes ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }

enum { M_LAYOUT = 10, M_BACK = 20, M_SIZE = 30, M_SIZE_LAST = 32, M_FPS20, M_FPS30, M_FPS60, M_QAUTO, M_Q50, M_Q70, M_Q85, M_CRISP, M_TOP, M_MUTE, M_SHOT, M_FULLSCREEN, M_FORGET, M_DISCONNECT, M_LOG };
static void command(int id)
{
	if (id >= M_LAYOUT && id < M_LAYOUT + L_COUNT) set.layout = id - M_LAYOUT;
	else if (id >= M_BACK && id < M_BACK + B_COUNT) set.back = id - M_BACK;
	else if (id >= M_SIZE && id <= M_SIZE_LAST) set.size = id - M_SIZE;
	else switch (id) {
	case M_FPS20: set.fps = 20; break;
	case M_FPS30: set.fps = 30; break;
	case M_FPS60: set.fps = 60; break;
	case M_QAUTO: set.quality = 0; break;
	case M_Q50: set.quality = 50; break;
	case M_Q70: set.quality = 70; break;
	case M_Q85: set.quality = 85; break;
	case M_CRISP: set.smooth = !set.smooth; for (auto &p : pic) p.k = 0; break;
	case M_TOP: set_top(!set.top); break;
	case M_MUTE: set.mute = !set.mute; break;
	case M_SHOT: screenshot(); break;
	case M_FULLSCREEN: go_full(!full); break;
	case M_FORGET: set.code = 0; client.known_code(0); say(L"The code will be asked for next time"); break;
	case M_DISCONNECT: client.disconnect(); break;
	case M_LOG: ShellExecuteW(win, L"open", ini.substr(0, ini.rfind(L'\\')).c_str(), nullptr, nullptr, SW_SHOWNORMAL); return;
	default: return;
	}
	send_options();
	save_settings();
	redraw();
}

static void menu(int x, int y)
{
	HMENU m = CreatePopupMenu(), l = CreatePopupMenu(), b = CreatePopupMenu(), q = CreatePopupMenu(), f = CreatePopupMenu();
	auto add = [](HMENU h, int id, const wchar_t *t, bool on = false) { AppendMenuW(h, MF_STRING | (on ? MF_CHECKED : 0), id, t); };
	for (int i = 0; i < L_COUNT; i++) add(l, M_LAYOUT + i, layout_name[i], set.layout == i);
	for (int i = 0; i < B_COUNT; i++) add(b, M_BACK + i, back_name[i], set.back == i);
	add(q, M_QAUTO, L"Automatic, by Wi-Fi", !set.quality); add(q, M_Q50, L"Low", set.quality == 50); add(q, M_Q70, L"Medium", set.quality == 70); add(q, M_Q85, L"High", set.quality == 85);
	add(f, M_FPS20, L"20", set.fps == 20); add(f, M_FPS30, L"30", set.fps == 30); add(f, M_FPS60, L"60 (New 3DS)", set.fps == 60);
	AppendMenuW(m, MF_POPUP, (UINT_PTR)l, L"Layout\tL"); AppendMenuW(m, MF_POPUP, (UINT_PTR)b, L"Background");
	AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
	add(m, M_SIZE + 2, L"Automatic size: sharp if it stays smooth\tP", set.size == 2); add(m, M_SIZE, L"Always sharp (full size)\tP", set.size == 0); add(m, M_SIZE + 1, L"Always fast (half size)\tP", set.size == 1);
	AppendMenuW(m, MF_POPUP, (UINT_PTR)q, L"Quality"); AppendMenuW(m, MF_POPUP, (UINT_PTR)f, L"Pictures per second, at most");
	add(m, M_CRISP, L"Crisp pixels", !set.smooth);
	AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
	add(m, M_MUTE, L"Mute\tM", set.mute); add(m, M_SHOT, L"Screenshot\tS"); add(m, M_FULLSCREEN, L"Full screen\tF", full); add(m, M_TOP, L"Always on top\tT", set.top);
	AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
	add(m, M_LOG, L"Show the log file"); add(m, M_FORGET, L"Forget the code"); add(m, M_DISCONNECT, L"Disconnect");
	int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, x, y, 0, win, nullptr);
	DestroyMenu(m);
	if (id) command(id);
}

static void connect_typed()
{
	if (address.empty()) { typing_address = true; redraw(); return; }
	client.choose(std::string(address.begin(), address.end()));
	typing_address = false;
}

static void set_volume_at(float x)
{
	for (auto &h : hits) if (h.id == H_VOLUME) { set.volume = std::clamp((int)std::lround((x - h.r.left) * 100 / (h.r.right - h.r.left)), 0, 100); set.mute = 0; }
	redraw();
}

static void click(int id, float x)
{
	POINT p; GetCursorPos(&p);
	auto list = client.found();
	typing_address = id == H_ADDRESS;
	if (id >= H_FOUND) { if (id - H_FOUND < (int)list.size()) client.choose(list[id - H_FOUND].ip); }
	else switch (id) {
	case H_LAYOUT:  command(M_LAYOUT + (set.layout + 1) % L_COUNT); break;
	case H_PICTURE: command(M_SIZE + (set.size + 1) % 3); break;
	case H_PHOTO:   screenshot(); break;
	case H_FULL:    go_full(!full); break;
	case H_MORE:    menu(p.x, p.y); break;
	case H_MUTE:    command(M_MUTE); break;
	case H_VOLUME:  drag_volume = true; SetCapture(win); set_volume_at(x); break;
	case H_CONNECT: connect_typed(); break;
	}
	redraw();
}

static void key(int c)                               // characters
{
	const Phase ph = client.phase();
	if (ph == Phase::NeedCode) {
		if (c == 8 && !typed.empty()) typed.pop_back();
		else if (c >= '0' && c <= '9' && typed.size() < 4) typed += (wchar_t)c;
		if (typed.size() == 4) { client.enter_code(_wtoi(typed.c_str())); typed.clear(); }
	} else if (ph != Phase::Streaming) {
		if (c == 13) connect_typed();
		else if (c == 8 && !address.empty()) address.pop_back();
		else if (((c >= '0' && c <= '9') || c == '.' || c == ',') && address.size() < 15) { address += c == ',' ? L'.' : (wchar_t)c; typing_address = true; }
	} else switch (towlower((wint_t)c)) {
	case 'l': command(M_LAYOUT + (set.layout + 1) % L_COUNT); say(layout_name[set.layout]); break;
	case 'p': command(M_SIZE + (set.size + 1) % 3); say(size_name[set.size]); break;
	case 'm': command(M_MUTE); say(set.mute ? L"Muted" : L"Sound on"); break;
	case 's': screenshot(); break;
	case 'f': go_full(!full); break;
	case 't': command(M_TOP); say(set.top ? L"Always on top" : L"No longer always on top"); break;
	case '+': case '-': set.volume = std::clamp(set.volume + (c == '+' ? 5 : -5), 0, 100); set.mute = 0; say(fmt(L"Volume %d %%", set.volume)); break;
	}
	redraw();
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
	switch (m) {
	case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(h, &ps); paint(); EndPaint(h, &ps); return 0; }
	case WM_ERASEBKGND: return 1;
	case WM_SIZE: if (rt) rt->Resize(D2D1::SizeU(LOWORD(l), HIWORD(l))); redraw(); return 0;
	case WM_DPICHANGED: {
		dpi = LOWORD(w) / 96.f;
		lose_target();
		auto *r = (RECT *)l;
		SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
		return 0;
	}
	case WM_GETMINMAXINFO: ((MINMAXINFO *)l)->ptMinTrackSize = { (LONG)(440 * dpi), (LONG)(300 * dpi) }; return 0;
	case WM_NEWS: {
		static Phase before = Phase::Searching;
		Phase p = client.phase();
		if (p != before) {
			before = p;
			SetThreadExecutionState(ES_CONTINUOUS | (p == Phase::Streaming ? ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED : 0));
			if (p == Phase::Streaming) { if (client.code_now() && client.code_now() != set.code) { set.code = client.code_now(); save_settings(); } bar_until = now_s() + 4; typing_address = false; }
			else for (auto &x : pic) x.serial = 0;
			typed.clear();
		}
		redraw();
		return 0;
	}
	case WM_TIMER: {
		double t = now_s();
		float want = client.phase() == Phase::Streaming && (t < bar_until || drag_volume) ? 1.f : 0.f;
		if (std::fabs(bar_a - want) > .01f) { bar_a += (want - bar_a) * .35f; redraw(); } else if (bar_a != want) { bar_a = want; redraw(); }
		if (full && client.phase() == Phase::Streaming && t - last_move > 3) SetCursor(nullptr);
		static double slow;
		if (t - slow > .5) { slow = t; if (client.phase() != Phase::Streaming || (toast_until && t > toast_until)) { if (t > toast_until) toast_until = 0; redraw(); } }
		return 0;
	}
	case WM_MOUSEMOVE: {
		POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
		if (p.x == mouse.x && p.y == mouse.y) return 0;
		mouse = p;
		last_move = now_s(); bar_until = last_move + 2.5;
		if (!tracking) { TRACKMOUSEEVENT e = { sizeof e, TME_LEAVE, h, 0 }; TrackMouseEvent(&e); tracking = true; }
		if (drag_volume) { set_volume_at(p.x / dpi); return 0; }
		int was = hot; hot = -1;
		for (auto &x : hits) if (inside(x.r, p.x / dpi, p.y / dpi)) hot = x.id;
		if (hot != was) redraw();
		return 0;
	}
	case WM_MOUSELEAVE: tracking = false; hot = -1; if (bar_until > now_s() + .4) bar_until = now_s() + .4; redraw(); return 0;
	case WM_LBUTTONDOWN: { int id = 0; for (auto &x : hits) if (inside(x.r, GET_X_LPARAM(l) / dpi, GET_Y_LPARAM(l) / dpi)) id = x.id; click(id, GET_X_LPARAM(l) / dpi); return 0; }
	case WM_LBUTTONUP: if (drag_volume) { drag_volume = false; ReleaseCapture(); save_settings(); } return 0;
	case WM_LBUTTONDBLCLK: { bool on = false; for (auto &x : hits) on |= inside(x.r, GET_X_LPARAM(l) / dpi, GET_Y_LPARAM(l) / dpi); if (!on && client.phase() == Phase::Streaming) go_full(!full); else proc(h, WM_LBUTTONDOWN, w, l); return 0; }
	case WM_MOUSEWHEEL: if (client.phase() == Phase::Streaming) key(GET_WHEEL_DELTA_WPARAM(w) > 0 ? '+' : '-'); return 0;
	case WM_CONTEXTMENU: { int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l); if (x == -1) { RECT r; GetWindowRect(h, &r); x = r.left + 40; y = r.top + 60; } menu(x, y); return 0; }
	case WM_CHAR: key((int)w); return 0;
	case WM_KEYDOWN:
		if (w == VK_ESCAPE) go_full(false);
		else if (w == VK_F11) go_full(!full);
		else if (w == 'V' && GetKeyState(VK_CONTROL) < 0 && OpenClipboard(h)) {
			if (HANDLE d = GetClipboardData(CF_UNICODETEXT)) if (auto *t = (wchar_t *)GlobalLock(d)) { for (int i = 0; t[i] && i < 32; i++) key(t[i]); GlobalUnlock(d); }
			CloseClipboard();
		}
		return 0;
	case WM_CLOSE:
		if (full) go_full(false);
		{ WINDOWPLACEMENT p = { sizeof p, 0, 0, {}, {}, {} }; GetWindowPlacement(h, &p); RECT r = p.rcNormalPosition; set.x = r.left; set.y = r.top; set.w = r.right - r.left; set.h = r.bottom - r.top; }
		save_settings();
		DestroyWindow(h);
		return 0;
	case WM_DESTROY: PostQuitMessage(0); return 0;
	}
	return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR line, int show)
{
	CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d)) ||
	    FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown **)&dw))) {
		MessageBoxW(nullptr, L"Direct2D is not available on this PC. Mooncast needs Windows 10 or 11.", L"KvC Mooncast", MB_ICONERROR);
		return 1;
	}
	auto font = [&](float px, DWRITE_FONT_WEIGHT w) { IDWriteTextFormat *f = nullptr; dw->CreateTextFormat(L"Segoe UI", nullptr, w, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, px, L"en-us", &f); return f; };
	f_small = font(13, DWRITE_FONT_WEIGHT_SEMI_BOLD); f_mid = font(15, DWRITE_FONT_WEIGHT_SEMI_BOLD); f_big = font(21, DWRITE_FONT_WEIGHT_SEMI_BOLD); f_huge = font(33, DWRITE_FONT_WEIGHT_SEMI_BOLD);
	load_settings();

	WNDCLASSEXW c = { sizeof c, CS_DBLCLKS, proc, 0, 0, inst, LoadIconW(inst, MAKEINTRESOURCEW(1)), LoadCursorW(nullptr, IDC_ARROW), nullptr, nullptr, L"KvCMooncast", LoadIconW(inst, MAKEINTRESOURCEW(1)) };
	RegisterClassExW(&c);
	HDC dc = GetDC(nullptr); dpi = GetDeviceCaps(dc, LOGPIXELSX) / 96.f; ReleaseDC(nullptr, dc);
	RECT area; SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
	bool fresh = set.w < 300 || set.h < 200;
	RECT at = { set.x, set.y, set.x + set.w, set.y + set.h };
	if (!fresh && !MonitorFromRect(&at, MONITOR_DEFAULTTONULL)) fresh = true;       // that monitor is gone
	if (fresh) {
		int ih = std::min((int)((area.bottom - area.top) * .86), (int)(960 * dpi)), iw = std::max(ih * 400 / 480, (int)(560 * dpi));
		RECT r = { 0, 0, iw, ih };
		AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
		set.w = r.right - r.left; set.h = std::min<int>(r.bottom - r.top, area.bottom - area.top);
		set.x = area.left + (area.right - area.left - set.w) / 2; set.y = area.top + (area.bottom - area.top - set.h) / 2;
	}
	win = CreateWindowExW(0, c.lpszClassName, L"KvC Mooncast", WS_OVERLAPPEDWINDOW, set.x, set.y, set.w, set.h, nullptr, nullptr, inst, nullptr);
	if (!win) return 1;
	if (set.top) set_top(true);
	ShowWindow(win, show);
	SetTimer(win, 1, 33, nullptr);
	CreateThread(nullptr, 0, sound_thread, nullptr, 0, nullptr);

	client.log = [](const std::string &line) {
		static bool first = true;
		const wstring path = ini.substr(0, ini.rfind(L'\\')) + L"\\log.txt";
		FILE *f = _wfopen(path.c_str(), first ? L"w" : L"a");
		if (!f) return;
		SYSTEMTIME n; GetLocalTime(&n);
		if (first) fprintf(f, "KvC Mooncast " MC_VERSION "\n");
		fprintf(f, "%02d:%02d:%02d  %s\n", n.wHour, n.wMinute, n.wSecond, line.c_str());
		fclose(f);
		first = false;
	};
	client.notify = [](char) { PostMessageW(win, WM_NEWS, 0, 0); };
	client.known_code(set.code);
	send_options();
	if (line && *line) client.choose(std::string(line, line + wcslen(line)));       // mooncast.exe 192.168.1.23
	client.begin();
	MSG m;
	while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
	client.notify = nullptr;
	ExitProcess(0);
}
