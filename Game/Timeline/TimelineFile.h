#pragma once
#include "../../Engine/Component/Timeline.h"
#include "../../Engine/Component/InterpolationTimelineTrack.h"
#include "../Actor/Runtime/Motion.h"
#include <functional>
#include <string>
#include <utility>
#include <vector>

class Animator;
class BaseCollider;

namespace TimelineFile
{
	enum class Type { Hitbox, Tracking, PlaySpeed, Param, Vfx, BodyReaction };

	namespace Limits
	{
		constexpr int kMaxFrames = 3600;
		constexpr float kSpeedMin = 0.05f, kSpeedMax = 10.0f;
		constexpr float kReachMin = 0.1f, kReachMax = 10.0f;
		constexpr float kWarpGainMin = 0.0f, kWarpGainMax = 1.0f;
		constexpr float kMaxStepMin = 0.0f, kMaxStepMax = 1.0f;
		constexpr float kVfxOffsetMin = -2.0f, kVfxOffsetMax = 8.0f;
		constexpr float kVfxScaleMin = 0.1f, kVfxScaleMax = 10.0f;
	}
	constexpr const char* kVfxFolder = "Game/Assets/Vfx/";
	std::vector<std::string> GetVfxNames();
	const char* TypeName(Type type);

	using Reach = MotionNumbers;

	struct Clip
	{
		std::string clip;
		int start = 0;
		int clipIn = 0;
		int clipOut = 0;
		int GetEnd() const { return start + (clipOut - clipIn); }
	};
	struct Track
	{
		Type type = Type::Hitbox;
		std::string id;
		int start = 0;
		int end = 0;
		std::string hitbox;
		std::string tracking;
		Reach reach;
		float speed = 1.0f;
		std::string param;
		std::string effect;
		float offsetY = 0.0f;
		float scale = 1.0f;
		std::string reaction;
		std::string note;
	};
	struct Doc
	{
		std::string displayName;
		int length = 0;
		bool loop = false;
		std::vector<Clip> clips;
		std::vector<Track> tracks;
	};

	bool Read(const std::string& path, Doc& doc, std::vector<std::string>& problems);
	bool Parse(const std::string& text, Doc& doc, std::vector<std::string>& problems);

	std::string ToText(const Doc& doc);

	struct Offer
	{
		std::vector<std::string> hitboxes;
		std::vector<std::string> tracking;
		std::vector<std::string> params;
		std::vector<std::string> vfx;
		std::vector<std::string> reactions;
		std::function<int(const std::string& clip)> clipFrames;
	};
	bool Check(const std::string& path, const Offer& offer, Doc& doc, std::vector<std::string>& problems);
	bool CheckText(const std::string& text, const Offer& offer, Doc& doc, std::vector<std::string>& problems);

	struct Bindings
	{
		Animator* animator = nullptr;
		std::vector<std::pair<std::string, BaseCollider*>> hitboxes;
		MotionOwner* motions = nullptr;
		std::vector<std::pair<std::string, std::function<void(bool)>>> params;
		std::function<void(const std::string&, float, float)> vfx;
		struct Reactions
		{
			std::vector<std::string> names;
			std::function<int(const std::string& reaction)> frames;
			std::function<void(const std::string& reaction, float progress)> apply;
			std::function<void()> clear;
		} reactions;
	};

	Timeline* Build(const std::string& path, const Bindings& bindings, Doc& doc, std::vector<std::string>& problems);
	Timeline* Load(const std::string& path, const Bindings& bindings, Doc& doc);
}
