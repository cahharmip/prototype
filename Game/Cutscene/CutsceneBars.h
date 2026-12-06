#pragma once
#include "ICutsceneBar.h"
#include <memory>
#include <string>
#include <vector>

// The bar types a .cutscene may use, by the word in its "type". Each type tells one receiver one thing; a type that
// takes the enemy's own calls (its clip, its dust, its target, its next phase) names only "enemy".
namespace CutsceneBars
{
	std::unique_ptr<ICutsceneBar> Make(const std::string& type); // null = no such type
	std::vector<std::string> Types();                            // every type, for the problems a file lists
}
