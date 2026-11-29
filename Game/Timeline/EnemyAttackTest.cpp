#include "EnemyAttackTest.h"
#include "../Actor/Runtime/InputActions.h"
#include "../../Engine/Core/JsonStrict.h"
#include <fstream>

using nlohmann::json;

namespace
{
	// more often than every tick there is nothing new to see; a minute is already too late to tune by
	constexpr int kCheckTicksMin = 1, kCheckTicksMax = 3600;
}

bool EnemyAttackTest::Load(const std::string& path, Tuning& out)
{
	out = Tuning{};
	std::vector<std::string> problems;
	json j;
	{
		std::ifstream in(path);
		if (!in) problems.push_back("cannot open the file");
		else
		{
			j = json::parse(in, nullptr, false);
			if (j.is_discarded() || !j.is_object()) problems.push_back("not a valid JSON object");
		}
	}
	Tuning read;
	if (problems.empty())
	{
		JsonStrict::Strict s{ problems };
		s.Keys(j, "file", { "version", "repeatAttackKey", "fileCheckTicks" });
		int version = 0;
		s.Int(j, "version", version, 1, 1, "file");
		if (const json* key = s.Find(j, "repeatAttackKey", "file"))
		{
			read.repeatKeyName = key->is_string() ? key->get<std::string>() : "";
			read.repeatKey = InputKeyFromName(read.repeatKeyName);
			if (read.repeatKey < 0)
				problems.push_back("file.repeatAttackKey = " + key->dump() + " is not a key name (A-Z, 0-9, Space, Shift, Control, Tab, Enter)");
		}
		s.Int(j, "fileCheckTicks", read.fileCheckTicks, kCheckTicksMin, kCheckTicksMax, "file");
	}
	if (!problems.empty())
	{
		std::wstring msg = L"ENEMY ATTACK TEST REFUSED " + Debug::ToWideString(path.c_str()) + L" (" + std::to_wstring(problems.size()) +
			L" problems: no repeat-attack key, the attack files are not reloaded while the game runs):\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		return false;
	}
	out = read;
	return true;
}
