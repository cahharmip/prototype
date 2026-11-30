#include "HitReaction.h"
#include "../../Engine/Core/JsonStrict.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <fstream>

using nlohmann::json;

namespace
{
	const char* kKindKeys[] = { "flinch", "hurt", "countered" }; // Kind order
	const char* kFromKeys[] = { "front", "back", "left", "right" }; // From order
	// a lean past 90 degrees folds the spine over; a swing past 90 would carry the victim toward the attacker
	constexpr float kLeanMin = 0.0f, kLeanMax = 90.0f;
	constexpr float kSwingMin = 0.0f, kSwingMax = 90.0f;
	// a flinch shorter than a few frames never shows; longer than a second overlaps the next hits of a combo
	constexpr float kFlinchSecondsMin = 0.05f, kFlinchSecondsMax = 1.0f;
	// a bend longer than its clip would be cut by the clip's end anyway; the countered timeline is 120 frames long
	constexpr int kHurtBendMaxFrames = 240, kCounteredMaxFrames = 120;
}

const char* HitReaction::KindName(Kind kind) { return kKindKeys[(int)kind]; }
const char* HitReaction::FromName(From from) { return kFromKeys[(int)from]; }

bool HitReaction::Load(const std::string& path, Tuning& out)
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
		s.Keys(j, "file", { "version", "sideSwingDegrees", "flinchSeconds", "hurtBendFrames", "hurtBendRiseFrames", "counteredBendFrames",
			"leanDegrees", "headSnapDegrees", "twistDegrees" });
		int version = 0;
		s.Int(j, "version", version, 1, 1, "file");
		s.Num(j, "sideSwingDegrees", read.sideSwingDegrees, kSwingMin, kSwingMax, "file");
		s.Num(j, "flinchSeconds", read.flinchSeconds, kFlinchSecondsMin, kFlinchSecondsMax, "file");
		s.Int(j, "hurtBendFrames", read.hurtBendFrames, 1, kHurtBendMaxFrames, "file");
		s.Int(j, "hurtBendRiseFrames", read.hurtBendRiseFrames, 0, kHurtBendMaxFrames - 1, "file");
		if (read.hurtBendRiseFrames >= read.hurtBendFrames)
			problems.push_back("hurtBendRiseFrames must be below hurtBendFrames (the bend has to settle after it peaks)");
		s.Int(j, "counteredBendFrames", read.counteredBendFrames, 1, kCounteredMaxFrames, "file");
		// three tables of the same shape: per direction the blow comes from, degrees per reaction
		auto table = [&](const char* key, float (&out)[(int)From::Count][(int)Kind::Count])
		{
			const json* t = s.Find(j, key, "file");
			if (t == nullptr) return;
			if (!t->is_object()) { problems.push_back(std::string(key) + " must be an object of directions (front, back, left, right)"); return; }
			s.Keys(*t, key, { "front", "back", "left", "right" });
			for (int d = 0; d < (int)From::Count; ++d)
			{
				const std::string where = std::string(key) + "." + kFromKeys[d];
				const json* row = s.Find(*t, kFromKeys[d], key);
				if (row == nullptr) continue;
				if (!row->is_object()) { problems.push_back(where + " must be an object (flinch, hurt, countered)"); continue; }
				s.Keys(*row, where, { "flinch", "hurt", "countered" });
				for (int k = 0; k < (int)Kind::Count; ++k) s.Num(*row, kKindKeys[k], out[d][k], kLeanMin, kLeanMax, where);
			}
		};
		table("leanDegrees", read.leanDegrees);
		table("headSnapDegrees", read.headSnapDegrees);
		table("twistDegrees", read.twistDegrees);
	}
	if (!problems.empty())
	{
		std::wstring msg = L"ENEMY REACTIONS REFUSED " + Debug::ToWideString(path.c_str()) + L" (" + std::to_wstring(problems.size()) +
			L" problems: nothing leans, every push goes straight away from the attacker):\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
		return false;
	}
	out = read;
	Debug::Log(L"Enemy reactions: " + Debug::ToWideString(path.c_str()) + L" loaded (side swing " +
		Debug::ToWideString(JsonStrict::Fmt(out.sideSwingDegrees).c_str()) + L" deg)\n");
	return true;
}

DirectX::XMFLOAT3 HitReaction::Push(DirectX::XMFLOAT3 attackerPos, DirectX::XMFLOAT3 victimPos, SwingSide side, float swingDegrees)
{
	const float dx = victimPos.x - attackerPos.x, dz = victimPos.z - attackerPos.z, len = sqrtf(dx * dx + dz * dz);
	const float fx = len > FLT_EPSILON ? dx / len : 0.0f, fz = len > FLT_EPSILON ? dz / len : 1.0f;
	// the attacker's right as it faces the victim: dir x up (the world is right-handed, the camera's LookAtRH)
	const float rx = -fz, rz = fx;
	// a blow from the left travels toward the attacker's right, one from the right toward its left
	const float sign = side == SwingSide::Left ? 1.0f : side == SwingSide::Right ? -1.0f : 0.0f;
	const float yaw = DirectX::XMConvertToRadians(sign * swingDegrees);
	return { fx * cosf(yaw) + rx * sinf(yaw), 0.0f, fz * cosf(yaw) + rz * sinf(yaw) };
}

HitReaction::Lean HitReaction::Read(DirectX::XMFLOAT3 push, float victimYawDegrees, const Tuning& tuning)
{
	Lean lean;
	lean.push = push;
	const float yaw = DirectX::XMConvertToRadians(victimYawDegrees);
	const float fx = sinf(yaw), fz = cosf(yaw);  // its forward
	const float rx = -fz, rz = fx;               // its right (forward x up, as in Push)
	lean.towardBack = -(push.x * fx + push.z * fz);
	lean.towardRight = push.x * rx + push.z * rz;
	// pushed back = hit from the front; pushed to its right = hit from its left
	float weight[(int)From::Count];
	weight[(int)From::Front] = (std::max)(0.0f, lean.towardBack);
	weight[(int)From::Back] = (std::max)(0.0f, -lean.towardBack);
	weight[(int)From::Left] = (std::max)(0.0f, lean.towardRight);
	weight[(int)From::Right] = (std::max)(0.0f, -lean.towardRight);
	int strongest = 0;
	for (int d = 0; d < (int)From::Count; ++d)
	{
		weight[d] *= weight[d];
		if (weight[d] > weight[strongest]) strongest = d;
	}
	lean.from = (From)strongest;
	for (int k = 0; k < (int)Kind::Count; ++k)
		for (int d = 0; d < (int)From::Count; ++d)
		{
			lean.degrees[k] += weight[d] * tuning.leanDegrees[d][k];
			lean.headDegrees[k] += weight[d] * tuning.headSnapDegrees[d][k];
			lean.twistDegrees[k] += weight[d] * tuning.twistDegrees[d][k];
		}
	return lean;
}
