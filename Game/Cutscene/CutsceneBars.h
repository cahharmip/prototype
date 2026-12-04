#pragma once
#include "ICutsceneBar.h"
#include <memory>
#include <string>
#include <vector>

// The bar kinds a .cutscene may use, by the word in its "type". Each kind tells one receiver one thing; a kind that
// takes the enemy's own calls (its clip, its dust, its target, its next phase) names only "enemy".
namespace CutsceneBars
{
	std::unique_ptr<ICutsceneBar> Make(const std::string& type); // null = no such kind
	std::vector<std::string> Types();                            // every kind, for the problems a file lists
}
