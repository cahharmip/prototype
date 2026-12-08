#pragma once
#include "ICutsceneBar.h"
#include <memory>
#include <string>
#include <vector>

namespace CutsceneBars
{
	std::unique_ptr<ICutsceneBar> Make(const std::string& type);
	std::vector<std::string> GetTypes();
}
