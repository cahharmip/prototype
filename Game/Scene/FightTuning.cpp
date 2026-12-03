#include "FightTuning.h"
#include "../../Engine/Core/JsonUtil.h"
#include "../Data/DataFile.h"
#include <filesystem>
#include <fstream>
#include <sstream>

using nlohmann::json;
using nlohmann::ordered_json;

namespace
{
	constexpr int kVersion = 1;

	json ReadJson(const std::string& path)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file) return json();
		std::stringstream text;
		text << file.rdbuf();
		json root = json::parse(text.str(), nullptr, false);
		return root.is_object() ? root : json();
	}

	// one part from an object that is not its own file (arena.json's "embers", a section of the old fight.json)
	void LoadPart(ISectionReader& part, const char* kind, const json& object, const std::string& source)
	{
		DataFile file(kind, kVersion);
		file.SetRootReader(&part);
		DataProblems problems;
		file.LoadText(object.dump(), source, problems);
		problems.Log(source);
	}

	// the part's own file when there is one, else its keys from the old fight.json
	void LoadOwnOrOld(ISectionReader& part, const char* kind, const char* path, const json& oldFight, std::initializer_list<const char*> oldKeys)
	{
		if (std::filesystem::exists(path))
		{
			DataFile file(kind, kVersion);
			file.SetRootReader(&part);
			file.Load(path);
			return;
		}
		if (oldFight.is_null()) return;
		json object = json::object();
		for (const char* key : oldKeys) if (oldFight.contains(key)) object[key] = oldFight[key];
		Debug::Log(Debug::ToWideString((std::string(kind) + ": no " + path + " yet, read from " + FightTuning::kOldFightPath +
			" (Save writes its own file)\n").c_str()));
		LoadPart(part, kind, object, std::string(FightTuning::kOldFightPath) + " (" + kind + ")");
	}

	bool WriteJson(const std::string& path, json content)
	{
		content["version"] = kVersion;
		JsonUtil::RoundAll(content);
		std::ofstream out(path);
		if (!out) return false;
		out << content.dump(2);
		return (bool)out;
	}
}

void FightTuning::Load()
{
	const json oldFight = std::filesystem::exists(kOldFightPath) ? ReadJson(kOldFightPath) : json();
	LoadOwnOrOld(screen, "screen fx", kScreenFxPath, oldFight, { "screenProfiles", "hurtFlash" });
	LoadOwnOrOld(hitVfx, "hit vfx", kHitVfxPath, oldFight, { "hitVfx", "sparkEmissive" });

	if (std::filesystem::exists(kStagePath))
	{
		DataFile file("stage", kVersion);
		file.SetRootReader(&stage);
		file.Load(kStagePath);
	}
	else if (oldFight.contains("stageCollision"))
	{
		// the old file's player / enemy sizes are the actors' bodyRadius / bodyHeight stats now: not read here
		json collision = oldFight["stageCollision"];
		collision.erase("player");
		collision.erase("enemy");
		Debug::Log(Debug::ToWideString((std::string("stage: no ") + kStagePath + " yet, read from " + kOldFightPath +
			" (its body sizes are the actors' stats now; Save writes stage.json)\n").c_str()));
		LoadPart(stage, "stage", collision, std::string(kOldFightPath) + " (stageCollision)");
	}

	const json arena = ReadJson(kArenaPath);
	if (arena.contains("embers")) LoadPart(embers, "embers", arena["embers"], std::string(kArenaPath) + " (embers)");
	else if (oldFight.contains("embers"))
	{
		Debug::Log(Debug::ToWideString((std::string("embers: not in ") + kArenaPath + " yet, read from " + kOldFightPath + "\n").c_str()));
		LoadPart(embers, "embers", oldFight["embers"], std::string(kOldFightPath) + " (embers)");
	}
}

bool FightTuning::Save() const
{
	bool isSaved = WriteJson(kScreenFxPath, screen.ToJson());
	isSaved &= WriteJson(kHitVfxPath, hitVfx.ToJson());
	isSaved &= WriteJson(kStagePath, stage.ToJson());
	// arena.json belongs to the arena (its hidden parts): only "embers" is replaced, in place
	ordered_json arena = ordered_json::object();
	{
		std::ifstream file(kArenaPath, std::ios::binary);
		if (file) arena = ordered_json::parse(file, nullptr, false);
		if (arena.is_discarded() || !arena.is_object()) arena = ordered_json::object();
	}
	json emberJson = embers.ToJson();
	JsonUtil::RoundAll(emberJson);
	arena["embers"] = ordered_json::parse(emberJson.dump());
	std::ofstream out(kArenaPath);
	if (!out) return false;
	out << arena.dump(2);
	return isSaved && (bool)out;
}
