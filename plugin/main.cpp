// KvC Moon Mods: four mods for Pokemon Ultra Moon 1.2, all on when the game starts.
// SELECT in the game opens the menu, where each can be switched off.
//
// The addresses and replacement code are the community's: JourneyOver/CTRPF-AR-CHEAT-CODES (critical hits,
// hatching), biometrix76/AlolanCTRPluginFramework and semaj14/Multi-PokemonFramework (GPL-3.0; shiny, money,
// and the way of patching the battle module). Written for CTRPluginFramework 0.8.
#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <string>
#include <vector>

namespace CTRPluginFramework
{
	using Code = std::vector<u32>;

	// Replacement code in the game's own program, which stays in memory the whole time.
	struct Change { u32 address; Code code; Code before; };

	static bool Apply(Change &c)
	{
		if (!c.before.empty()) return true;
		Code old(c.code.size());
		if (!Process::Patch(c.address, c.code.data(), c.code.size() * 4, old.data())) return false;
		c.before = old;
		return true;
	}
	static void Undo(Change &c)
	{
		if (c.before.empty()) return;
		Process::Patch(c.address, c.before.data(), c.before.size() * 4);
		c.before.clear();
	}

	// ---------------------------------------------------------------- always shiny
	static Change g_shiny = { 0x320CF0, { 0xEA00001C }, {} };
	static void Shiny(MenuEntry *e) { if (e->IsActivated()) Apply(g_shiny); else Undo(g_shiny); }

	// ---------------------------------------------------------------- eggs hatch at once
	static Change g_hatchCode = { 0x5BBE40, { 0xE59D000C, 0xE59F500C, 0xE1500005, 0x03A00000, 0x11A00004, 0xE12FFF1E, 0x00704650 }, {} };
	static Change g_hatchCall = { 0x4AF604, { 0xEB04320D }, {} };
	static void Hatch(MenuEntry *e)
	{
		if (e->IsActivated()) { if (Apply(g_hatchCode)) Apply(g_hatchCall); }   // the code first, then the jump to it
		else { Undo(g_hatchCall); Undo(g_hatchCode); }
	}

	// ---------------------------------------------------------------- your hits are always critical
	// Its jump is in the battle module, which the game loads for every battle.
	static Change g_critCode = { 0x5BBB90, { 0xE59D0000, 0xE92D401E, 0xE59A1008, 0xE2813004, 0xE281401C, 0xE4932004, 0xE1500002,
	                                         0x03A01001, 0x058D1018, 0xE1530004, 0x1AFFFFF9, 0xE8BD801E }, {} };
	static const u32 CritJump = 0x08087FF0, CritOld = 0xE59D0000, CritNew = 0xEBF976E6;

	static bool InBattle(void)
	{
		u32 state = 0; u8 kind = 0;
		return Process::Read32(0x30000158, state) && state == 0x40001 && Process::Read8(0x30000180, kind) && kind == 3;
	}
	static void SwapBattleCode(u32 address, u32 from, u32 to)
	{
		MemInfo m; PageInfo p; u32 id; Handle h;
		if (R_FAILED(svcQueryMemory(&m, &p, address)) || m.state == MEMSTATE_FREE || !(m.perm & MEMPERM_READ)) return;
		if (*(vu32 *)address != from) return;              // only over exactly what is expected there
		if (R_FAILED(svcGetProcessId(&id, CUR_PROCESS_HANDLE)) || R_FAILED(svcOpenProcess(&h, id))) return;
		const bool locked = !(m.perm & MEMPERM_WRITE);
		if (!locked || R_SUCCEEDED(svcControlProcessMemory(h, m.base_addr, 0, m.size, MEMOP_PROT, MEMPERM_READ | MEMPERM_WRITE | MEMPERM_EXECUTE)))
		{
			Process::Patch(address, to);
			if (locked) svcControlProcessMemory(h, m.base_addr, 0, m.size, MEMOP_PROT, m.perm);
		}
		svcCloseHandle(h);
	}
	static void Crit(MenuEntry *e)
	{
		if (e->IsActivated())
		{
			if (InBattle() && Apply(g_critCode)) SwapBattleCode(CritJump, CritOld, CritNew);
		}
		else
		{
			if (InBattle()) SwapBattleCode(CritJump, CritNew, CritOld);
			Undo(g_critCode);
		}
	}

	// ---------------------------------------------------------------- money
	static void Money(MenuEntry *e)
	{
		u16 name = 0; u32 money = 0;
		if (!e->IsActivated()) return;
		if (!Process::Read16(0x33012850, name) || !name) return;     // no save loaded yet: the trainer has no name
		if (Process::Read32(0x33015210, money) && money < 9999999) Process::Write32(0x33015210, 9999999);
	}

	// KvCMoonMods.txt next to the plugin: what it saw and did, for finding faults
	static void Log(const std::string &line, bool fresh = false)
	{
		File f;
		if (File::Open(f, "KvCMoonMods.txt", File::RWC | (fresh ? File::TRUNCATE : File::APPEND)) == 0) f.WriteLine(line);
	}
	static void Report(void)                 // called every frame; writes a line whenever something has changed
	{
		static u32 last = ~0u;
		u32 now = (g_shiny.before.empty() ? 0 : 1) | (g_hatchCall.before.empty() ? 0 : 2) | (g_critCode.before.empty() ? 0 : 4) | (InBattle() ? 8 : 0);
		if (now == last) return;
		last = now;
		Log(Utils::Format("shiny %d, hatch %d, crit %d, battle %d", now & 1, now >> 1 & 1, now >> 2 & 1, now >> 3));
	}

	void PatchProcess(FwkSettings &) {}
	void OnProcessExit(void) {}

	int main(void)
	{
		PluginMenu *menu = new PluginMenu("KvC Moon Mods", 1, 0, 0,
			"Four mods for Pokemon Ultra Moon 1.2. They are on when the game starts; switch off what you do not want.");
#ifndef TEST_NOSYNC
		menu->SynchronizeWithFrame(true);
#endif
		MenuEntry *all[] = {
			new MenuEntry("Always shiny", Shiny, "Every new Pokemon is shiny."),
			new MenuEntry("Always critical hits", Crit, "Your attacks are always critical hits."),
			new MenuEntry("Eggs hatch at once", Hatch, "Eggs in your party hatch after a few steps."),
			new MenuEntry("Money always full", Money, "Keeps your money at 9,999,999. It stays in your save."),
		};
		// The addresses fit version 1.2 (2080) only. On another version nothing starts by itself.
		const bool fits = Process::GetTitleID() == 0x00040000001B5100ULL && Process::GetVersion() == 2080;
		for (MenuEntry *e : all) { *menu += e; if (fits) e->Enable(); }
		Log(Utils::Format("KvC Moon Mods 1.0, title %08X, version %d (2080 is 1.2), mods %s", (u32)Process::GetTitleID(), Process::GetVersion(), fits ? "on" : "off"), true);
		*menu += Report;
#ifndef TEST_NONOTIFY
		OSD::Notify(fits ? "KvC Moon Mods: 4 mods on. SELECT: menu" : "KvC Moon Mods: not version 1.2, mods are off");
#endif
#ifdef TEST_DIRECT
		Log("direct");
		for (;;) { Shiny(all[0]); Crit(all[1]); Hatch(all[2]); Money(all[3]); Report(); Sleep(Milliseconds(16)); }
#endif
		menu->Run();
		delete menu;
		return 0;
	}
}
