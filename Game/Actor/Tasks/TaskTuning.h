#pragma once
#include "../../../Engine/Library/nlohmann/json.hpp"
#include "../Body/ActorBody.h"
#include "../Runtime/Actor.h"
#include "../../../Engine/Component/StateTimelineTrack.h"
#include <string>
#include <vector>

// What every Task file reads its "tuning" with (Q-10 / Q-13): a missing or mistyped value is ONE problem line, the
// loader refuses the whole file with all of them. No defaults in C++: a number the designer did not write is an
// error, never a silent fallback.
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
	// which side the blow comes from: "left" | "right" | "straight" (the victim's reaction follows it)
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
	// a frame window [start, end) on the Task's timeline: { "start": 12, "end": 18 }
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

	// Armor: over a window of the Task's timeline the state's bool param is on, and the actor's hitRule that reads
	// that param turns a hit on the body into Absorbed. The counter and an armored pose share these two, so a hit
	// on either is classified by the same param + hitRule, never by a second invulnerability path.
	inline void BindArmor(const nlohmann::json& t, const std::vector<ParamDecl>& schema, ParamTable& instance, Param<bool>& armor,
		std::vector<std::string>& problems)
	{
		std::string id;
		if (Text(t, "armorParam", id, problems)) armor.Bind(schema, instance, id, problems);
	}
	// the Task owns `armor` and the body's playlist plays the track only while that Task runs, so the reference holds
	inline ITimelineTrack* ArmorTrack(const Window& window, const Param<bool>& armor)
	{
		return new StateTimelineTrack<bool>(window.start, window.end, true, false, [&armor](const bool& on) { armor.Set(on); });
	}

	// the body a Task plays on (Bind); null = the actor has no ActorBody (then the Task does nothing)
	inline ActorBody* BodyOf(ActorRuntime& actor) { return dynamic_cast<ActorBody*>(actor.body); }

	// Bind-time name checks (Q-13): a name the tuning gives that the body does not have is one problem line, so a
	// typo refuses the actor at load instead of asserting (clips) or silently doing nothing (colliders) in a fight.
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
