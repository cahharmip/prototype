#pragma once
#include "../Actor/Runtime/Actor.h"
#include <memory>
#include <vector>

struct ImDrawList;
struct ImFont;

// The tester's side of the actors' modes (D-43 resolved: "a mode that can switch so I can let other people test").
// The actor files declare the modes and the rows read them; this only chooses options and shows the choice.
// Generic over every actor and mode: no mode id appears in C++.
namespace TesterModes
{
	// once per scene start, after the actors loaded. A headless run takes each mode's flag (no flag = the file's
	// default; an unknown option = HEADLESS REFUSED). A live run gets back what the tester picked before a Retry,
	// because a restart reloads the actors from their files.
	void Apply(std::vector<std::unique_ptr<ActorRuntime>>& actors);
	// what the panel does when a tester picks an option (mid-fight is fine: see ModeSet::Choose); kept through a Retry
	void Switch(ActorRuntime& actor, int mode, int option);
	// the F1 panel's section: one choice per mode
	void DrawPanel(std::vector<std::unique_ptr<ActorRuntime>>& actors);
	// the on-screen label, so a tester always knows which mode they play ("Rush gain: Auto-gain")
	void DrawLabel(ImDrawList* dl, ImFont* font, float screenHeight, const std::vector<std::unique_ptr<ActorRuntime>>& actors);
}
