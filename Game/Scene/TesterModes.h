#pragma once
#include "../Actor/Runtime/Actor.h"
#include <memory>
#include <string>
#include <vector>

struct ImDrawList;
struct ImFont;
struct ImVec2;

namespace TesterModes
{
	std::wstring Apply(std::vector<std::unique_ptr<ActorRuntime>>& actors);
	void Switch(ActorRuntime& actor, int mode, int option);
	void DrawPanel(std::vector<std::unique_ptr<ActorRuntime>>& actors);
	void DrawLabel(ImDrawList* dl, ImFont* font, const ImVec2& barTopLeft, const std::vector<std::unique_ptr<ActorRuntime>>& actors);
}
