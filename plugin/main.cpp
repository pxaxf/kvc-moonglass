// KvC Moon Mods: selectable mods for Pokemon Ultra Moon 1.2.
// Moonfix writes which ones start switched on; SELECT in the game opens the menu, where each can be switched.
//
// The mods themselves are data, in mods.py. Addresses and replacement code are the community's:
// JourneyOver/CTRPF-AR-CHEAT-CODES, biometrix76/AlolanCTRPluginFramework and semaj14/Multi-PokemonFramework
// (GPL-3.0, also for the way of unlocking the battle module). Written for CTRPluginFramework 0.8.
#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <string>
#include <vector>
#include "csvc.h"
#include "mods.h"
#include "levels.h"
#include "moves.h"
#include <algorithm>

#ifdef TEST_MENU                                      // a thread like the game's: made without the framework, loads modules all the time
extern "C" void OnLoadCro(void);
static u8 g_stack[0x4000] __attribute__((aligned(8)));
static void Game(void *) { for (;;) { OnLoadCro(); svcSleepThread(3000000LL); } }
#endif

namespace CTRPluginFramework
{
	using Code = std::vector<u32>;
	static Code       g_before[MODS][20];            // what stood there, per part; empty = not changed
	static bool       g_on[MODS], g_module[MODS];    // wanted; and done in the module that is loaded now
	static MenuEntry *g_entry[MODS];

	static void Log(const std::string &line, bool fresh = false)      // KvCMoonMods.txt next to the plugin
	{
		File f;
		if (File::Open(f, "KvCMoonMods.txt", File::RWC | (fresh ? File::TRUNCATE : File::APPEND)) == 0) f.WriteLine(line);
	}

	// ---------------------------------------------------------------- the game's own program
	static bool Put(int m, int i)
	{
		const ModPart &p = MOD[m].part[i];
		if (!g_before[m][i].empty()) return true;
		Code old(p.n), now(p.now, p.now + p.n);
		if (!Process::Patch(p.at, now.data(), p.n * 4, old.data())) return false;
		g_before[m][i] = old;
		return true;
	}
	static void Take(int m, int i)
	{
		Code &b = g_before[m][i];
		if (b.empty()) return;
		Process::Patch(MOD[m].part[i].at, b.data(), b.size() * 4);
		b.clear();
	}

	// ---------------------------------------------------------------- modules the game loads, such as the battle
	// While a module is in use the console locks the memory it was loaded into, even for reading.
	static bool Reach(u32 address, MemPerm perm, u32 atLeast)
	{
		MemInfo m; PageInfo p; u32 id; Handle h;
		if (R_FAILED(svcQueryMemory(&m, &p, address)) || m.state == MEMSTATE_FREE) return false;
		if ((m.perm & atLeast) == atLeast) return true;
		if (R_FAILED(svcGetProcessId(&id, CUR_PROCESS_HANDLE)) || R_FAILED(svcOpenProcess(&h, id))) return false;
		Result r = svcControlProcessMemory(h, m.base_addr, 0, m.size, MEMOP_PROT, perm);
		svcCloseHandle(h);
		return R_SUCCEEDED(r);
	}
	static const MemPerm ALL = (MemPerm)(MEMPERM_READ | MEMPERM_WRITE | MEMPERM_EXECUTE);

	static bool Writable(u32 a) { MemInfo m; PageInfo p; return R_SUCCEEDED(svcQueryMemory(&m, &p, a)) && (m.perm & MEMPERM_WRITE); }

	static bool Holds(const ModPart &p, const u32 *what)
	{
		if (!Reach(p.at, MEMPERM_READ, MEMPERM_READ)) return false;
		for (int i = 0; i < p.n; i++) if (((vu32 *)p.at)[i] != what[i]) return false;
		return true;
	}
	static bool InBattle(void)
	{
		u32 state = 0; u8 kind = 0;
		return Process::Read32(0x30000158, state) && state == 0x40001 && Process::Read8(0x30000180, kind) && kind == 3;
	}
	// Every place must hold exactly what is expected, or nothing is written.
	static bool Swap(const ModInfo &mod, int set, bool on)
	{
		int n = 0;
		for (int pass = 0; pass < 2; pass++)
		{
			for (int i = 0; i < mod.parts; i++)
			{
				const ModPart &p = mod.part[i];
				if (p.kind == 'P' || p.set != set) continue;
				if (!pass) { if (!Holds(p, on ? p.was : p.now)) return false; n++; continue; }
				const bool open = Writable(p.at);
				if (!open && !Reach(p.at, ALL, MEMPERM_WRITE)) return false;
				for (int k = 0; k < p.n; k++) ((vu32 *)p.at)[k] = on ? p.now[k] : p.was[k];
				svcFlushEntireDataCache();
				svcInvalidateEntireInstructionCache();
				if (!open) Reach(p.at, MEMPERM_READ, 8);     // lock it again (8: always)
			}
			if (!n) return false;
		}
		return true;
	}

	// ---------------------------------------------------------------- one mod, every frame
	static bool SaveLoaded(void) { u16 name = 0; return Process::Read16(0x33012850, name) && name; }     // the trainer has a name

	static void Special(int kind)
	{
		u32 money = 0; u16 v = 0;
		if (!SaveLoaded()) return;
		if (kind == 1 && Process::Read32(0x33015210, money) && money < 9999999) Process::Write32(0x33015210, 9999999);
		if (kind == 2 && Process::Read16(0x33015328, v) && v < 9999)            Process::Write16(0x33015328, 9999);
		if (kind == 3 && Process::Read16(0x33012890, v) && !(v & 1))            Process::Write16(0x33012890, v | 1);
	}

	// Hold A to skip texts: taps B, about 12 times a second, for as long as A stays down.
	// The console renews the button data every 4 ms, so a tap has to be written again and again while it lasts.
	//
	// That takes a thread, and a thread must never outlive the plugin's memory: Luma3DS removes that memory when the
	// game closes, and on an Old 3DS also whenever HOME is pressed. So the thread
	//  - exists only while A is held,
	//  - is one of the framework's own (Luma3DS recognises those, and freezes them before it moves the memory),
	//  - has ended before the framework answers that the game may close, go to HOME or sleep.
	static volatile bool g_away = false;             // closing, at HOME, or asleep
	static volatile u32 g_magic = 0;
	static volatile bool g_off = false, g_alive = false;
	static vu32 *Pad(int i) { return &hidSharedMem[10 + i * 4]; }
	static bool HoldsA(void) { if (!hidSharedMem) return false; u32 i = hidSharedMem[4]; return *Pad(i < 8 ? i : 7) & KEY_A; }
	static void Tap(void *)
	{
#ifdef TEST_DIRECT
		g_magic = *(u32 *)getThreadLocalStorage();
#endif
		while (!g_away && !g_off && HoldsA())
		{
			for (int t = 0; t < 80 && !g_away; t++) { for (int i = 0; i < 8; i++) *Pad(i) |= KEY_B; svcSleepThread(500000LL); }
			for (int i = 0; i < 8; i++) *Pad(i) &= ~KEY_B;
			for (int t = 0; t < 10 && !g_away; t++) svcSleepThread(4000000LL);
		}
		g_alive = false;                             // the last thing it does
	}
	static void Skipper(bool on)
	{
		static ThreadEx *thread = nullptr;           // the framework's threads run once: a new one for every hold
		static u64 since = 0;
		g_off = !on;
		if (g_alive) return;
		if (thread) { thread->Join(true); delete thread; thread = nullptr; since = 0; }
		if (!on || g_away || !HoldsA()) { since = 0; return; }
		const u64 now = svcGetSystemTick();
		if (!since) since = now;
		if (now - since < 500ULL * 268123) return;     // half a second
		g_alive = true;
		thread = new ThreadEx(Tap, 0x1000, 0x1A, -2);
		if (R_FAILED(thread->Start(nullptr))) { g_alive = false; delete thread; thread = nullptr; since = 0; }
	}
	static void OnEvent(Process::Event e)            // the framework waits for this before it answers Luma3DS
	{
		g_away = e == Process::Event::EXIT || e == Process::Event::SLEEP_ENTER || e == Process::Event::HOME_ENTER || e == Process::Event::SWAP_ENTER;
		if (!g_away) return;
		for (int i = 0; i < 100 && g_alive; i++) svcSleepThread(2000000LL);
		svcSleepThread(5000000LL);
	}

	// ---------------------------------------------------------------- fast level-ups
	static Levels::Watch g_watch;
	static bool g_quick = false;                     // on, and the party in memory has been understood
	static bool g_wish[MODS];                        // what is ticked, also while something else does the work
	static bool IsExp(int m) { const char *i = MOD[m].id; return i[0] == 'e' && i[1] == 'x' && i[2] == 'p'; }
	static u32 Factor(void)
	{
		for (int m = 0; m < MODS; m++) if (g_wish[m] && IsExp(m)) { u32 n = 0; for (const char *c = MOD[m].id + 3; *c; c++) n = n * 10 + *c - '0'; return n; }
		return 1;
	}
	static std::string Name(const Levels::Mon &m)
	{
		std::string s;
		for (int i = 0; i < 12; i++)
		{
			const u32 c = Levels::G16(m.d + 0x40 + 2 * i);
			if (!c) break;
			if (c < 0x80) s += (char)c;
			else if (c < 0x800) { s += (char)(0xC0 | c >> 6); s += (char)(0x80 | (c & 63)); }
			else { s += (char)(0xE0 | c >> 12); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
		}
		return s.empty() ? "Pokemon" : s;
	}
	static std::string MoveName(int move)
	{
		static int l = -1;
		if (l < 0) switch (System::GetSystemLanguage())
		{
			case LanguageId::French: l = 1; break;
			case LanguageId::German: l = 2; break;
			case LanguageId::Italian: l = 3; break;
			case LanguageId::Spanish: l = 4; break;
			default: l = 0;
		}
		if (!move) return "-";
		const char *n = move < (int)(sizeof MOVENAME[0] / sizeof MOVENAME[0][0]) ? MOVENAME[l][move] : nullptr;
		return n ? n : Utils::Format("Move %d", move);
	}
	static u8 *Slot(u32 key, Levels::Mon &m)         // where that Pokemon is now
	{
		for (int i = 0; i < 6; i++) { u8 *p = (u8 *)Levels::PARTY + i * Levels::STEP; if (Levels::Read(p, m) == Levels::GOOD && Levels::Key(m) == key) return p; }
		return nullptr;
	}
	// ---- the choice of moves: the top screen tells what the marked move does (moves.h)
	enum { WIDTH = 285, LINES = 10, ROW = 235 };                       // of the window that the framework shows there; of a line in the list
	static int Wide(const std::string &s) { return (int)OSD::GetTextWidth(true, s); }
	static std::string Fit(const std::string &text, int lines = LINES)      // broken between words, never longer than the window
	{
		std::string out, line, word;
		int n = 1;
		bool full = false;
		for (size_t i = 0; i <= text.size() && !full; i++)
		{
			const char c = i < text.size() ? text[i] : '\n';
			if (c != ' ' && c != '\n') { word += c; continue; }
			const std::string more = line.empty() ? word : line + " " + word;
			if (!line.empty() && Wide(more) > WIDTH)
			{
				if (n == lines) { line += "..."; full = true; break; }
				out += line + "\n"; n++; line = word;
			}
			else line = more;
			word.clear();
			if (c == '\n' && i < text.size())
			{
				if (n == lines) { full = true; break; }
				out += line + "\n"; n++; line.clear();
			}
		}
		return out + line;
	}
	static const MoveRow &Row(int move) { return MOVE[move > 0 && move < (int)(sizeof MOVE / sizeof *MOVE) ? move : 0]; }
	static std::string Power(const MoveRow &r) { return r.power ? Utils::Format("power %d", r.power) : std::string(r.kind ? "power varies" : "no damage"); }
	static std::string About(int move, int pp = 0)                      // pp: with the PP Ups it has got
	{
		static const char *const kind[3] = { "status move", "physical", "special" };
		const MoveRow &r = Row(move);
		std::string s = MoveName(move) + ": " + MOVETYPE[r.type] + ", " + kind[r.kind] + "\n";
		if (r.kind) s += r.power ? Utils::Format("Power %d, ", r.power) : std::string("Power varies, ");
		s += r.accuracy ? Utils::Format(r.kind ? "accuracy %d%%, " : "Accuracy %d%%, ", r.accuracy) : std::string(r.kind ? "always hits, " : "");
		return s + Utils::Format("%d uses (PP)\n", pp ? pp : r.pp) + MOVETEXT[r.text];
	}
	static std::string Short(int move, int pp)                          // for a line in the list, if it fits
	{
		const std::string s = MoveName(move), l = s + Utils::Format(" (%s, %d PP)", Power(Row(move)).c_str(), pp);
		return Wide(l) <= ROW ? l : s;
	}
	static std::vector<std::string> g_top;                             // for every line of the list: what the top screen says
	static void Marked(Keyboard &k, KeyboardEvent &e)
	{
		if (e.type == KeyboardEvent::SelectionChanged && (size_t)e.selectedIndex < g_top.size()) k.GetMessage() = g_top[e.selectedIndex];
	}
	// top: one text for every line of the list. at: the line that is marked at the start.
	static int Ask(const std::vector<std::string> &choice, const std::vector<std::string> &top, int at)
	{
		// "Hold A to skip texts" would press B here and close the list. And who still holds A shall not choose with it.
		g_off = true;
		for (int i = 0; i < 1000 && (g_alive || HoldsA()) && !g_away; i++) Sleep(Milliseconds(10));
		if (g_away) return -1;
		g_top.clear();
		for (const std::string &t : top) g_top.push_back(Fit(t));
#ifdef TEST_DIRECT                                    // the emulator test cannot show the list: always the first line
		Keyboard k(g_top[at], choice);
		k.OnKeyboardEvent(Marked);
		k.ChangeSelectedEntry(at);
		size_t right = k.GetMessage() == g_top[at];
		for (size_t i = 0; i < choice.size(); i++)
		{
			k.ChangeSelectedEntry(i);                                // what the buttons do too
			right += k.GetMessage() == g_top[i];
			Log("[" + choice[i] + "]\n" + g_top[i]);
		}
		Log(Utils::Format("the text follows the list: %d of %d", (int)right, (int)choice.size() + 1));
		return 0;
#else
		Keyboard k(g_top[at], choice);
		k.OnKeyboardEvent(Marked);
		k.ChangeSelectedEntry(at);
		return k.Open();                              // -1: B
#endif
	}
	static int Uses(const Levels::Mon &m, int i) { return Row(Levels::Move(m, i)).pp * (5 + (m.d[0x66 + i] & 3)) / 5; }
	static void ChooseMoves(const Levels::Done &d)
	{
		Levels::Mon m;
		for (;;)
		{
			if (!Slot(d.key, m)) return;
			u16 move[40]; u8 level[40];
			const int n = Levels::NewMoves(m, d.from, move, level, 40);
			if (!n) return;
			std::vector<std::string> l, t;
			for (int i = 0; i < n; i++)
			{
				l.push_back(Utils::Format("%s (Lv. %d)", MoveName(move[i]).c_str(), level[i]));
				t.push_back(Name(m) + Utils::Format(", level %d: learn a new move?\n\n", Levels::Level(m)) + About(move[i]));
			}
			std::string has = Name(m) + " knows:";
			for (int i = 0; i < 4; i++) if (Levels::Move(m, i)) has += "\n- " + Short(Levels::Move(m, i), Uses(m, i));
			l.push_back("Done"); t.push_back(has);
			const int a = Ask(l, t, 0);
			if (a < 0 || a >= n) return;

			// Once more what it does: who taps on the list has not seen it yet. When a move has to go, "Back" is marked
			// first, so that pressing A too often never costs one.
			int place = Levels::Free(m);
			const bool free = place >= 0;
			l.clear(); t.clear();
			const std::string head = Name(m) + " learns " + MoveName(move[a]) + ".\n";
			if (free) { l.push_back("Learn it"); t.push_back(About(move[a])); }
			else for (int i = 0; i < 4; i++)
			{
				const int old = Levels::Move(m, i);
				l.push_back(Short(old, Uses(m, i)));
				t.push_back(head + "Forget this one for it?\n\n" + About(old, Uses(m, i)));
			}
			l.push_back("Back"); t.push_back(free ? About(move[a]) : About(move[a]) + "\n\nWhich move should it forget?");
			const int b = Ask(l, t, free ? 0 : (int)l.size() - 1);
			if (b < 0 || b >= (int)l.size() - 1) continue;
			if (!free) place = b;
			u8 *p = Slot(d.key, m);                   // read again: time has passed
			if (!p) return;
			Levels::Teach(m, place, move[a]);
			Levels::Write(p, m);
			Log(Name(m) + " learns " + MoveName(move[a]));
#ifdef TEST_DIRECT
			return;
#endif
		}
	}
	static void Quick(bool on)
	{
		static u32 tick = 0;
		if (!on) { if (g_quick || g_watch.seen) g_watch.Reset(); g_quick = false; return; }
		if (g_away || tick++ % 30 || !SaveLoaded()) return;
		if (!Process::CheckAddress(Levels::PARTY, MEMPERM_READ | MEMPERM_WRITE) || !Process::CheckAddress(Levels::PARTY + 6 * Levels::STEP, MEMPERM_READ | MEMPERM_WRITE)) return;
		const bool given = g_watch.Tick((u8 *)Levels::PARTY, InBattle(), Factor());
		if (g_watch.seen && !g_quick) { g_quick = true; Log("fast level-ups: party understood"); }
		if (!given) return;
		const int n = g_watch.count;
		g_watch.count = 0;
		for (int i = 0; i < n; i++)
		{
			const Levels::Done d = g_watch.done[i];
			Levels::Mon m;
			if (!Slot(d.key, m)) continue;
			const std::string s = Name(m) + (d.to > d.from ? Utils::Format(": level %d -> %d", d.from, d.to) : std::string(": more EXP"));
			Log(s);
			OSD::Notify(s, Color::Lime);
			if (d.waits) OSD::Notify(Name(m) + " can evolve after its next battle.", Color::Yellow);
			ChooseMoves(d);
		}
	}

	static bool Blocked(int m)              // something that is on already changes the same code
	{
		for (int i = 0; i < CLASHES; i++)
		{
			if (!CLASH[i].hard || (CLASH[i].a != m && CLASH[i].b != m)) continue;
			if (g_on[CLASH[i].a == m ? CLASH[i].b : CLASH[i].a]) return true;
		}
		return false;
	}

	static void Warn(int m)
	{
		for (int i = 0; i < CLASHES; i++)
		{
			int o = CLASH[i].a == m ? CLASH[i].b : CLASH[i].b == m ? CLASH[i].a : -1;
			if (o < 0 || !g_on[o]) continue;
			OSD::Notify(std::string(MOD[m].name) + " + " + MOD[o].name + ":", Color::Orange);
			OSD::Notify(CLASH[i].why, Color::Orange);
		}
	}

	static void Step(int m, bool on)
	{
		const ModInfo &mod = MOD[m];
		static u32 tick[MODS];
		g_wish[m] = on;
		if (g_quick && IsExp(m)) on = false;         // the battle gives normal experience, Quick() the rest
		if (on && !g_on[m])
		{
			if (Blocked(m)) return;                  // Warn() has said why; it starts when the other one is switched off
			g_on[m] = true;
		}
		if (!on && !g_on[m] && mod.special != 5) return;
		g_on[m] = on;
		if (mod.special == 4) { Skipper(on); return; }
		if (mod.special == 5) { Quick(on); return; }
		if (mod.special) { if (on) Special(mod.special); return; }

		bool module = false, battle = false;
		for (int i = 0; i < mod.parts; i++) if (mod.part[i].kind != 'P') { module = true; battle = mod.part[i].battle; }

		// what only counts while a button is held
		u32 held = 0;
		if (on && (!mod.guard || (Reach(mod.guard, MEMPERM_READ, MEMPERM_READ) && *(vu32 *)mod.guard == mod.guard_is)))
			for (int i = 0; i < mod.parts && !held; i++) if (mod.part[i].key && Controller::IsKeyDown((Key)mod.part[i].key)) held = mod.part[i].key;
		for (int i = mod.parts - 1; i >= 0; i--) if (mod.part[i].key && mod.part[i].key != held) Take(m, i);

		if (on)
		{
			bool ready = true;
			if (module)                              // the added code goes in first, the jump to it last
			{
				ready = false;
				if (battle && !InBattle()) g_module[m] = false;
				else if (tick[m]++ % 8 == 0)
				{
					int sets = 0;
					for (int i = 0; i < mod.parts; i++) if (mod.part[i].set >= sets) sets = mod.part[i].set + 1;
					for (int s = 0; s < sets; s++)
					{
						bool fits = true, any = false;
						for (int i = 0; i < mod.parts; i++)
							if (mod.part[i].kind != 'P' && mod.part[i].set == s) { any = true; fits = fits && Holds(mod.part[i], mod.part[i].was); }
						if (!any || !fits) continue;
						bool code = true;
						for (int i = 0; i < mod.parts; i++) if (mod.part[i].kind == 'P') code = code && Put(m, i);
						if (code && Swap(mod, s, true)) g_module[m] = true;
					}
				}
			}
			for (int i = 0; ready && i < mod.parts; i++) if (!mod.part[i].key) ready = Put(m, i);
			for (int i = 0; ready && held && i < mod.parts; i++) if (mod.part[i].key == held) Put(m, i);
		}
		else
		{
			if (module) for (int s = 0; s < 2; s++) Swap(mod, s, false);
			for (int i = mod.parts - 1; i >= 0; i--) if (mod.part[i].kind == 'P') Take(m, i);
			g_module[m] = false;
		}
	}

	// The framework calls this for every mod that is ticked, but not only from its own thread: whenever the game loads a
	// module (a battle, a building, a menu), the game's own main thread calls it too, in the middle of the loading. There no
	// thread may be created (the framework crashes, as it did up to 2.3) and no window opened. So nothing happens here.
#ifdef TEST_OLD                                       // the test that shows the crash of 2.3
	static void Frame(MenuEntry *e) { for (int m = 0; m < MODS; m++) if (g_entry[m] == e) Step(m, e->IsActivated()); }
#else
	static void Frame(MenuEntry *) {}
#endif

	// Everything the mods do, once per picture. The framework calls this only from its own thread, and holds no lock meanwhile.
	static void Every(void)
	{
#ifdef TEST_OLD
		return;
#endif
		if (g_away) return;                          // the game is closing or at HOME: leave its memory alone
		for (int m = 0; m < MODS; m++)
		{
			static bool last[MODS];
			const bool on = g_entry[m]->IsActivated();
			if (on && !last[m]) Warn(m);
			last[m] = on;
			Step(m, on);
		}
	}

	static void Report(void)                 // writes a line whenever something has changed
	{
		static std::string last;
		static u32 tick = 0;
		if (g_away || tick++ % 30) return;       // twice a second is enough
		std::string now = InBattle() ? "battle:" : "running:";
		for (int m = 0; m < MODS; m++)
		{
			bool code = MOD[m].special != 0;
			for (int i = 0; i < MOD[m].parts; i++) if (!g_before[m][i].empty()) code = true;
			if (g_on[m] && (code || g_module[m])) now += std::string(" ") + MOD[m].id;
		}
		if (now != last) Log(now);
		last = now;
	}

	// One name per line, written by Moonfix. Without the file, the mods marked "on" in mods.py start.
	static void ReadChoice(bool (&start)[MODS])
	{
		File f;
		for (int m = 0; m < MODS; m++) start[m] = MOD[m].on;
		if (File::Open(f, "/3ds/moonfix/mods.txt", File::READ) != 0) return;
		for (int m = 0; m < MODS; m++) start[m] = false;
		std::string all(f.GetSize() < 4096 ? f.GetSize() : 4096, '\0');
		if (all.empty() || f.Read(&all[0], all.size()) != 0) return;
		all = "\n" + all + "\n";
		for (int m = 0; m < MODS; m++) start[m] = all.find(std::string("\n") + MOD[m].id + "\n") != std::string::npos;
	}

	void PatchProcess(FwkSettings &) {}

	int main(void)
	{
		PluginMenu *menu = new PluginMenu("KvC Moon Mods", 2, 5, 0,
			"Mods for Pokemon Ultra Moon 1.2. Choose in Moonfix which ones start switched on; switch any of them here.");
#ifndef TEST_MENU                                     // the emulator test has no picture the framework could wait for
		menu->SynchronizeWithFrame(true);
#endif
		Process::SetProcessEventCallback(OnEvent);
		// The addresses fit version 1.2 (2080) only. On another version nothing starts by itself.
		const bool fits = Process::GetTitleID() == 0x00040000001B5100ULL && Process::GetVersion() == 2080;
		bool start[MODS];
		ReadChoice(start);
		int count = 0;
		for (int g = 0; g < GROUPS; g++)
		{
			MenuFolder *folder = new MenuFolder(GROUP[g].name);
			for (int m = GROUP[g].first; m < (g + 1 < GROUPS ? GROUP[g + 1].first : MODS); m++)
			{
				g_entry[m] = new MenuEntry(MOD[m].name, Frame, MOD[m].help);
				*folder += g_entry[m];
				if (fits && start[m]) { g_entry[m]->Enable(); count++; }
			}
			*menu += folder;
		}
		Log(Utils::Format("KvC Moon Mods 2.5, title %08X, version %d (2080 is 1.2), %d mods chosen", (u32)Process::GetTitleID(), Process::GetVersion(), count), true);
		*menu += Every;
		*menu += Report;
#ifdef TEST_DIRECT
		int cut = 0, most = 0, wide = 0;                             // do all descriptions fit?
		for (int i = 1; i <= 728; i++)
			for (const std::string &t : { std::string("Knuddeluffxx, level 100: learn a new move?\n\n") + About(i), About(i) + "\n\nWhich move should it forget?", "Knuddeluffxx learns " + MoveName(i) + ".\nForget this one for it?\n\n" + About(i) })
			{
				const std::string f = Fit(t);
				const int n = 1 + (int)std::count(f.begin(), f.end(), '\n');
				if (n > most) most = n;
				if (f.size() >= 3 && !f.compare(f.size() - 3, 3, "...")) { cut++; Log("CUT " + f); }
				for (size_t a = 0; a < f.size(); ) { size_t b = f.find('\n', a); if (b == std::string::npos) b = f.size(); const int w = Wide(f.substr(a, b - a)); if (w > wide) wide = w; a = b + 1; }
			}
		Log(Utils::Format("descriptions: %d cut, at most %d lines, %d wide", cut, most, wide));
		for (int t = 0;; t++)                // the emulator test, without the menu
		{
			Controller::Update();
			Every();
			Report();
			static int held = 0;             // with A held: press HOME, come back, close
			if (g_alive) held++;
			if (g_alive && held % 60 == 0 && held <= 180)
			{
				OnEvent(held < 180 ? Process::Event::SWAP_ENTER : Process::Event::EXIT);
				Log(Utils::Format("%s: thread alive %d, mark %08X", held < 180 ? "HOME" : "closing", (int)g_alive, g_magic));
				if (held < 180) { Sleep(Milliseconds(500)); OnEvent(Process::Event::SWAP_EXIT); }
			}
			Sleep(Milliseconds(16));
		}
#endif
		OSD::Notify(fits ? Utils::Format("KvC Moon Mods: %d on. SELECT: menu", count) : std::string("KvC Moon Mods: not version 1.2, mods are off"));
#ifdef TEST_MENU
		*menu += []() { svcSleepThread(16000000LL); };
		Handle h; Log(Utils::Format("game thread %08X", (u32)svcCreateThread(&h, Game, 0, (u32 *)(g_stack + sizeof g_stack), 0x30, -2)));
#endif
		menu->Run();
		delete menu;
		return 0;
	}
}
