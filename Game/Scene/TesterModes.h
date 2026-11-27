#pragma once
#include "../Actor/Runtime/Actor.h"
#include <memory>
#include <string>
#include <vector>

struct ImDrawList;
struct ImFont;
struct ImVec2;

// The tester's side of the actors' modes (D-43 resolved: "a mode that can switch so I can let other people test").
// The actor files declare the modes and the rows read them; this only chooses options and shows the choice.
// Generic over every actor and mode: no mode id appears in C++.
namespace TesterModes
{
	// once per scene start, after the actors loaded; it also (re)reads the label's look (kLabelPath).
	// A headless run takes each mode's flag (no flag = the file's default) and returns the flag problems (an unknown
	// option, two modes on one flag) for Headless::RefuseFlagProblems; a flag that picks a non-default option is
	// written as a {"modes":...} line at the top of the tick log, so the log says which mode ran.
	// A live run gets back what the tester picked before a Retry (a restart reloads the actors from their files).
	std::wstring Apply(std::vector<std::unique_ptr<ActorRuntime>>& actors);
	// what the panel does when a tester picks an option (mid-fight is fine: see ModeSet::Choose); kept through a Retry
	void Switch(ActorRuntime& actor, int mode, int option);
	// the F1 panel's section: one choice per mode
	void DrawPanel(std::vector<std::unique_ptr<ActorRuntime>>& actors);
	// the on-screen label, so a tester always knows which mode they play ("Rush gain: Auto-gain"). It stands on the
	// player HP bar's top-left corner (the HUD passes it in). Hidden while the F1 panel is open: the panel shows the
	// same choice, and the label would draw over it.
	void DrawLabel(ImDrawList* dl, ImFont* font, const ImVec2& barTopLeft, const std::vector<std::unique_ptr<ActorRuntime>>& actors);
}
