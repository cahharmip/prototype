#pragma once
#include "../../../Engine/Library/nlohmann/json.hpp"
#include "../Body/ActorBody.h"
#include "../Runtime/Actor.h"
#include "../../../Engine/Component/StateTimelineTrack.h"
#include <string>
#include <vector>

namespace TaskTuning
{
	inline bool Num(const nlohmann::json& t, const char* key, float& out, std::vector<std::string>& problems)
	{
		auto it = t.find(key);
		if (it == t.end() || !it->is_number()) { problems.push_back(std::string("tuning \"") + key + "\" must be a number"); return false; }
		out = it->get<float>();
		return true;
	}
	inline bool Int(const nlohmann::json& t, const char* key, int& out, std::vector<std::string>& problems)
	{
		auto it = t.find(key);
		if (it == t.end() || !it->is_number_integer()) { problems.push_back(std::string("tuning \"") + key + "\" must be a whole number (frames@60)"); return false; }
		out = it->get<int>();
		return true;
	}
	inline bool Text(const nlohmann::json& t, const char* key, std::string& out, std::vector<std::string>& problems)
	{
		auto it = t.find(key);
		if (it == t.end() || !it->is_string() || it->get<std::string>().empty()) { problems.push_back(std::string("tuning \"") + key + "\" must be non-empty text"); return false; }
		out = it->get<std::string>();
		return true;
	}
	inline bool Flag(const nlohmann::json& t, const char* key, bool& out, std::vector<std::string>& problems)
	{
		auto it = t.find(key);
		if (it == t.end() || !it->is_boolean()) { problems.push_back(std::string("tuning \"") + key + "\" must be true / false"); return false; }
		out = it->get<bool>();
		return true;
	}
	inline bool Swing(const nlohmann::json& t, const char* key, SwingSide& out, std::vector<std::string>& problems)
	{
		auto it = t.find(key);
		if (it == t.end() || !it->is_string() || !ParseSwingSide(it->get<std::string>(), out))
		{
			problems.push_back(std::string("tuning \"") + key + "\" must be \"left\", \"right\" or \"straight\" (the side the blow comes from)");
			return false;
		}
		return true;
	}
	struct Window { int start = 0; int end = 0; };
	inline bool Frames(const nlohmann::json& t, const char* key, Window& out, std::vector<std::string>& problems)
	{
		auto it = t.find(key);
		if (it == t.end() || !it->is_object() || !it->contains("start") || !it->contains("end") ||
			!(*it)["start"].is_number_integer() || !(*it)["end"].is_number_integer())
		{
			problems.push_back(std::string("tuning \"") + key + "\" must be { \"start\": frame, \"end\": frame } (frames@60, end exclusive)");
			return false;
		}
		out = { (*it)["start"].get<int>(), (*it)["end"].get<int>() };
		if (out.end < out.start) { problems.push_back(std::string("tuning \"") + key + "\": end is before start"); return false; }
		return true;
	}

	inline void BindArmor(const nlohmann::json& t, const std::vector<ParamDecl>& schema, ParamTable& instance, Param<bool>& armor,
		std::vector<std::string>& problems)
	{
		std::string id;
		if (Text(t, "armorParam", id, problems)) armor.Bind(schema, instance, id, problems);
	}
	inline ITimelineTrack* ArmorTrack(const Window& window, const Param<bool>& armor)
	{
		return new StateTimelineTrack<bool>(window.start, window.end, true, false, [&armor](const bool& on) { armor.Set(on); });
	}

	inline ActorBody* BodyOf(ActorRuntime& actor) { return dynamic_cast<ActorBody*>(actor.body); }

	inline bool Clip(const ActorBody& body, const std::string& key, const std::string& id, std::vector<std::string>& problems)
	{
		if (body.HasClip(id)) return true;
		problems.push_back("tuning \"" + key + "\": \"" + id + "\" is not one of the body's clips");
		return false;
	}
	inline BaseCollider* Collider(const ActorBody& body, const std::string& key, const std::string& id, std::vector<std::string>& problems)
	{
		BaseCollider* c = body.FindCollider(id);
		if (c == nullptr) problems.push_back("tuning \"" + key + "\": \"" + id + "\" is not one of the body's colliders");
		return c;
	}
}
