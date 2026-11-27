#pragma once
// Headless mode (D-10 fake-input proof harness, D-35): ProjectBadass.exe --script <file> --seed <n> --log <file> [--trace]
// Without the flags the game runs normally. With them:
//   * input: the script replaces the OS at the InputManager (keys, left mouse button, pad buttons, both sticks), so
//     every input reader sees the same thing as live input. OS keys / pad reports / the cursor are ignored.
//   * time: exactly one fixed 60 Hz tick per frame, never the wall clock; no vsync wait. A run is the same on any PC.
//   * seed: the enemy's std::mt19937 (strafe side, run-in attack pick) starts from --seed instead of random_device.
//   * no title, no intro: straight into DemoScene's fight on tick 0 (the exe still starts where Game.cpp says).
//   * log: one JSON line per tick (fixed field order, floats %.4f, LF endings) to --log; the game quits after the
//     script's `end` tick. A broken script / missing flag is refused with ONE message listing every problem
//     ("HEADLESS REFUSED"), exit code 5, nothing runs.
//   * --trace: the actors' "why not" trace (D-11) goes into the tick line as "whynot":[...] on the ticks it has any.
//     Off by default, so a log without it is byte-identical to the logs recorded before the trace existed.
//   * game flags: any other "--name value" pair is kept for the game to read (Flag). The engine knows no game
//     words: the game's data names its flags (an actor mode's "headlessFlag", e.g. --rush-mode auto|store) and
//     checks the values. Once the game read its flags, RefuseFlagProblems refuses (same message, exit code 5) a
//     bad value, a flag with no value, and any "--name" nobody read (a typo is never silently ignored).
//     "--name=value" args are not game flags: they belong to the scratch tools (the capture patch).
// Script format (text, one command per line, '#' starts a comment, ticks start at 0 = the first DemoScene update):
//   <tick> press <button>     down on this tick, up on the next (one tap; two taps need at least 2 ticks between)
//   <tick> down <button>      held from this tick ...
//   <tick> up <button>        ... released on this tick
//   <tick> stick <x> <y>      left stick from this tick on, -1..1 (y + = up = camera forward); "stick 0 0" lets go
//   <tick> rstick <x> <y>     right stick (camera look while not locked on)
//   <tick> enemy_attack <basic|swipe|pattern1|pattern2|pattern3>
//                             the enemy's NEXT attack is this one and its cooldown ends now; its own states bring it
//                             in (far: the run-in, within attack range: a roar). Not a teleport, not a state set.
//   <tick> end                last tick that is logged; the game quits after it
// Buttons: pad  Square Cross Circle Triangle L1 R1 L2 R2 Share Options L3 R3 PS Touchpad DpadUp DpadRight DpadDown DpadLeft
//          keys A-Z 0-9 SPACE, mouse MouseLeft. Sample scripts: Tools/headless/*.txt.
// Tick line fields (in this order): tick, input (buttons that went down this tick),
//   player {state, pos [x,y,z], yaw (deg), hp, frame, buffer {action, frames}[, effects {id: stacks} while any is on]},
//   enemy {state, pos, yaw, hp, stagger, frame}, timescale (GameTime), hits ["<HitType>:<victim>", ...][, whynot [...]]
#include "../pch.h"
#include "Gamepad.h"
#include <shellapi.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>
#pragma comment(lib, "shell32.lib")

class Headless
{
public:
	struct Input
	{
		bool keys[256] = {};
		bool mouseLeft = false;
		uint32_t padDown = 0;
		uint32_t padPressed = 0; // went down on this tick (Gamepad's "pressed" edge)
		DirectX::XMFLOAT2 leftStick{};
		DirectX::XMFLOAT2 rightStick{};
	};

	static bool Active() { return s_active; }
	static bool Done() { return s_done; }
	static uint32_t Seed() { return s_seed; }
	static bool TraceOn() { return s_trace; }                         // --trace
	static int Tick() { return s_tick; }                              // the tick being updated now
	static const std::string& PressedText() { return s_pressedText; } // JSON array body: buttons down since last tick
	static std::string TakeEnemyAttack() { std::string s; s.swap(s_enemyAttack); return s; }
	// a game flag's value ("" = not given, or not a headless run: the flags belong to the proof harness only).
	// Asking marks the flag as read; a flag given with no value is kept as a problem for RefuseFlagProblems.
	static std::wstring Flag(const std::wstring& name)
	{
		if (!s_active) return L"";
		s_read.push_back(name);
		for (size_t i = 0; i < s_args.size(); ++i)
		{
			if (s_args[i] != name) continue;
			if (i + 1 < s_args.size() && s_args[i + 1].rfind(L"--", 0) != 0) return s_args[i + 1];
			s_flagProblems += L"  " + name + L" has no value\n";
			return L"";
		}
		return L"";
	}
	// after the game read every flag it knows: its own problems (bad values) plus the engine's (a flag with no value,
	// a "--name" nobody read) in ONE refusal (Q-13). Nothing to refuse = returns.
	static void RefuseFlagProblems(const std::wstring& gameProblems)
	{
		if (!s_active) return;
		std::wstring problems = gameProblems + s_flagProblems;
		static const wchar_t* kEngineFlags[] = { L"--script", L"--log", L"--seed", L"--trace" };
		for (const std::wstring& a : s_args)
		{
			if (a.rfind(L"--", 0) != 0 || a.find(L'=') != std::wstring::npos) continue;
			if (std::find(std::begin(kEngineFlags), std::end(kEngineFlags), a) != std::end(kEngineFlags)) continue;
			if (std::find(s_read.begin(), s_read.end(), a) == s_read.end()) problems += L"  unknown flag " + a + L" (nothing reads it)\n";
		}
		if (!problems.empty()) Refuse(problems);
	}
	static void Refuse(const std::wstring& problems)
	{
		Debug::Log(L"HEADLESS REFUSED (nothing ran):\n" + problems);
		ExitProcess(5);
	}

	static void Init(const wchar_t* commandLine);
	static const Input& BeginTick(); // before game->Update: this tick's script lines
	static void EndTick();           // after game->Update: quit after `end`
	static void WriteLine(const std::string& line)
	{
		if (s_log == nullptr || s_done) return;
		fwrite(line.data(), 1, line.size(), s_log);
		fputc('\n', s_log); // the file is binary: LF on every machine, so two runs compare byte for byte
	}

private:
	enum class Kind { Press, Down, Up, Stick, RStick, EnemyAttack, End };
	enum class Device { None, Key, Mouse, Pad };
	struct Event
	{
		int tick = 0;
		Kind kind = Kind::End;
		Device device = Device::None;
		int code = 0;
		float x = 0.0f, y = 0.0f;
		std::string text;
	};
	static const char* PadName(int b)
	{
		static const char* k[] = { "", "Square", "Cross", "Circle", "Triangle", "L1", "R1", "L2", "R2", "Share", "Options",
			"L3", "R3", "PS", "Touchpad", "DpadUp", "DpadRight", "DpadDown", "DpadLeft" };
		static_assert(std::size(k) == (size_t)PadButton::Count, "pad names follow PadButton");
		return k[b];
	}
	static bool ParseButton(const std::string& name, Device& device, int& code)
	{
		for (int b = 1; b < (int)PadButton::Count; ++b)
			if (name == PadName(b)) { device = Device::Pad; code = b; return true; }
		if (name == "MouseLeft") { device = Device::Mouse; code = 0; return true; }
		if (name == "SPACE") { device = Device::Key; code = VK_SPACE; return true; }
		if (name.size() == 1 && (std::isupper((unsigned char)name[0]) || std::isdigit((unsigned char)name[0])))
		{
			device = Device::Key; code = name[0]; return true;
		}
		return false;
	}
	static void SetButton(Device device, int code, bool down)
	{
		if (device == Device::Key) s_input.keys[code] = down;
		else if (device == Device::Mouse) s_input.mouseLeft = down;
		else if (device == Device::Pad) s_input.padDown = down ? (s_input.padDown | (1u << code)) : (s_input.padDown & ~(1u << code));
	}
	static void LoadScript(const std::wstring& path, std::wstring& problems);

	inline static bool s_active = false;
	inline static bool s_done = false;
	inline static bool s_trace = false;
	inline static uint32_t s_seed = 0;
	inline static int s_tick = 0;
	inline static int s_endTick = -1;
	inline static size_t s_next = 0;
	inline static std::vector<Event> s_events;
	inline static std::vector<Event> s_releaseNext; // taps: up again on the next tick
	inline static Input s_input;
	inline static bool s_prevKeys[256] = {};
	inline static bool s_prevMouse = false;
	inline static uint32_t s_prevPadDown = 0;
	inline static std::string s_pressedText;
	inline static std::string s_enemyAttack;
	inline static FILE* s_log = nullptr;
	inline static std::vector<std::wstring> s_args; // the whole command line, for Flag
	inline static std::vector<std::wstring> s_read; // the game flags the game asked for
	inline static std::wstring s_flagProblems;      // game flags given with no value
};

inline void Headless::Init(const wchar_t* commandLine)
{
	int argc = 0;
	wchar_t** argv = CommandLineToArgvW(commandLine, &argc);
	std::wstring script, log, seed;
	bool any = false;
	for (int i = 1; argv != nullptr && i < argc; ++i)
	{
		std::wstring a = argv[i];
		s_args.push_back(a);
		if (a == L"--trace") { s_trace = true; continue; } // a switch: it only matters together with the other three
		std::wstring* slot = a == L"--script" ? &script : a == L"--log" ? &log : a == L"--seed" ? &seed : nullptr;
		if (slot == nullptr) continue;
		any = true;
		if (i + 1 < argc) { *slot = argv[++i]; s_args.push_back(*slot); }
	}
	if (argv != nullptr) LocalFree(argv);
	if (!any) return; // a normal run

	std::wstring problems;
	if (script.empty()) problems += L"  --script <file> is missing\n";
	if (log.empty()) problems += L"  --log <file> is missing\n";
	if (seed.empty()) problems += L"  --seed <n> is missing\n";
	else
	{
		wchar_t* end = nullptr;
		s_seed = (uint32_t)wcstoul(seed.c_str(), &end, 10);
		if (end == nullptr || *end != 0) problems += L"  --seed is not a whole number: " + seed + L"\n";
	}
	if (!script.empty()) LoadScript(script, problems);
	if (problems.empty() && (_wfopen_s(&s_log, log.c_str(), L"wb") != 0 || s_log == nullptr)) problems += L"  cannot write --log " + log + L"\n";
	if (!problems.empty()) Refuse(problems);
	s_active = true;
	Debug::Log(L"Headless: script " + script + L", seed " + seed + L", end tick " + std::to_wstring(s_endTick) + L"\n");
}

inline void Headless::LoadScript(const std::wstring& path, std::wstring& problems)
{
	FILE* f = nullptr;
	if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || f == nullptr) { problems += L"  cannot open --script " + path + L"\n"; return; }
	char raw[512];
	int lineNo = 0;
	while (fgets(raw, sizeof(raw), f))
	{
		++lineNo;
		std::string s = raw;
		if (size_t hash = s.find('#'); hash != std::string::npos) s.erase(hash);
		std::vector<std::string> w;
		for (size_t i = 0; i < s.size();)
		{
			while (i < s.size() && std::isspace((unsigned char)s[i])) ++i;
			size_t j = i;
			while (j < s.size() && !std::isspace((unsigned char)s[j])) ++j;
			if (j > i) w.push_back(s.substr(i, j - i));
			i = j;
		}
		if (w.empty()) continue;
		auto bad = [&](const std::string& why) { problems += L"  line " + std::to_wstring(lineNo) + L": " + Debug::ToWideString(why.c_str()) + L"\n"; };
		auto unit = [](const std::string& t, float& out) { char* x = nullptr; out = strtof(t.c_str(), &x); return x != nullptr && *x == 0 && out >= -1.0f && out <= 1.0f; };

		char* end = nullptr;
		long tick = strtol(w[0].c_str(), &end, 10);
		if (end == nullptr || *end != 0 || tick < 0) { bad("the tick must be a whole number >= 0: " + w[0]); continue; }
		if (w.size() < 2) { bad("no command after the tick"); continue; }
		Event e;
		e.tick = (int)tick;
		const std::string& cmd = w[1];
		if (cmd == "press" || cmd == "down" || cmd == "up")
		{
			e.kind = cmd == "press" ? Kind::Press : cmd == "down" ? Kind::Down : Kind::Up;
			if (w.size() != 3 || !ParseButton(w[2], e.device, e.code)) { bad(cmd + ": unknown button " + (w.size() > 2 ? w[2] : std::string("(none)"))); continue; }
		}
		else if (cmd == "stick" || cmd == "rstick")
		{
			e.kind = cmd == "stick" ? Kind::Stick : Kind::RStick;
			if (w.size() != 4 || !unit(w[2], e.x) || !unit(w[3], e.y)) { bad(cmd + " needs <x> <y>, each in -1..1"); continue; }
		}
		else if (cmd == "enemy_attack")
		{
			e.kind = Kind::EnemyAttack;
			static const char* kNames[][2] = { { "basic", "attack_basic" }, { "swipe", "attack" }, { "pattern1", "attack_pattern1" },
				{ "pattern2", "attack_pattern2" }, { "pattern3", "attack_pattern3" } };
			for (auto& n : kNames) if (w.size() == 3 && w[2] == n[0]) e.text = n[1];
			if (e.text.empty()) { bad("enemy_attack needs one of basic|swipe|pattern1|pattern2|pattern3"); continue; }
		}
		else if (cmd == "end")
		{
			e.kind = Kind::End;
			if (s_endTick >= 0) { bad("a second end"); continue; }
			s_endTick = e.tick;
		}
		else { bad("unknown command " + cmd); continue; }
		s_events.push_back(e);
	}
	fclose(f);
	if (s_endTick < 0) problems += L"  no '<tick> end' line\n";
	for (const Event& e : s_events)
		if (s_endTick >= 0 && e.tick > s_endTick) { problems += L"  a command at tick " + std::to_wstring(e.tick) + L" comes after end\n"; break; }
	// same tick: file order (stable), so "down X" then "up X" on one tick is a no-op, as written
	std::stable_sort(s_events.begin(), s_events.end(), [](const Event& a, const Event& b) { return a.tick < b.tick; });
}

inline const Headless::Input& Headless::BeginTick()
{
	for (const Event& e : s_releaseNext) SetButton(e.device, e.code, false);
	s_releaseNext.clear();
	while (s_next < s_events.size() && s_events[s_next].tick == s_tick)
	{
		const Event& e = s_events[s_next++];
		switch (e.kind)
		{
		case Kind::Press: SetButton(e.device, e.code, true); s_releaseNext.push_back(e); break;
		case Kind::Down: SetButton(e.device, e.code, true); break;
		case Kind::Up: SetButton(e.device, e.code, false); break;
		case Kind::Stick: s_input.leftStick = { e.x, e.y }; break;
		case Kind::RStick: s_input.rightStick = { e.x, e.y }; break;
		case Kind::EnemyAttack: s_enemyAttack = e.text; break;
		case Kind::End: break;
		}
	}
	s_input.padPressed = s_input.padDown & ~s_prevPadDown;

	s_pressedText.clear();
	auto add = [](const std::string& name) { s_pressedText += (s_pressedText.empty() ? "\"" : ",\"") + name + "\""; };
	for (int k = 0; k < 256; ++k)
		if (s_input.keys[k] && !s_prevKeys[k]) add(k == VK_SPACE ? std::string("SPACE") : std::string(1, (char)k));
	if (s_input.mouseLeft && !s_prevMouse) add("MouseLeft");
	for (int b = 1; b < (int)PadButton::Count; ++b)
		if (s_input.padPressed & (1u << b)) add(PadName(b));
	memcpy(s_prevKeys, s_input.keys, sizeof(s_prevKeys));
	s_prevMouse = s_input.mouseLeft;
	s_prevPadDown = s_input.padDown;
	return s_input;
}

inline void Headless::EndTick()
{
	if (s_tick >= s_endTick)
	{
		s_done = true;
		if (s_log != nullptr) { fclose(s_log); s_log = nullptr; }
		Debug::Log(L"Headless: script end after tick " + std::to_wstring(s_tick) + L", quitting\n");
		PostQuitMessage(0);
		return;
	}
	++s_tick;
}
