#include "BodyReactionSet.h"
#include "BoneBend.h"
#include "../../../Engine/Library/nlohmann/json.hpp"
#include "../../../Engine/Library/imgui/imgui.h"
#include "../../../Engine/pch.h"
#include "../../Data/DataReader.h"
#include <algorithm>
#include <fstream>
#include <sstream>

using nlohmann::json;

namespace
{
	constexpr const char* kPushKey = "push";
	constexpr float kSideSwingMax = 90.0f; // past 90 a side blow would carry the victim toward the attacker

	struct ReactionEntry
	{
		const char* id;
		std::unique_ptr<IActorBodyReaction> (*create)();
	};
	const ReactionEntry kReactions[] = {
		{ "boneBend", [] { return std::unique_ptr<IActorBodyReaction>(std::make_unique<BoneBend>()); } },
	};
}

std::unique_ptr<IActorBodyReaction> BodyReactionSet::CreateReaction(const std::string& id)
{
	for (const ReactionEntry& entry : kReactions) if (id == entry.id) return entry.create();
	return nullptr;
}

bool BodyReactionSet::Load(const std::string& actorFile)
{
	sideSwingDegrees = 0.0f;
	reactions.clear();
	DataProblems problems;
	std::ifstream file(actorFile, std::ios::binary);
	std::stringstream text;
	if (file) text << file.rdbuf();
	const json root = json::parse(text.str(), nullptr, false);
	if (!file || root.is_discarded() || !root.is_object())
	{
		problems.Error("cannot read the actor file: no reactions, a straight push");
		problems.Log(actorFile + " (reactions)");
		return false;
	}
	const auto section = root.find("reactions");
	if (section == root.end())
	{
		Debug::Log(Debug::ToWideString((actorFile + ": no \"reactions\": the body only takes the hits, nothing leans\n").c_str()));
		return true;
	}
	{
		DataReader reader(*section, "reactions", problems);
		if (!reader.IsObject()) problems.Warn("reactions is not an object: ignored");
		else
		{
			DataReader push = reader.Child(kPushKey);
			push.Number("sideSwingDegrees", sideSwingDegrees, 0.0f, kSideSwingMax);
			for (auto entry = section->begin(); entry != section->end(); ++entry)
			{
				if (entry.key() == kPushKey) continue;
				reader.MarkRead(entry.key());
				std::unique_ptr<IActorBodyReaction> reaction = CreateReaction(entry.key());
				if (reaction == nullptr) { problems.Warn("reactions." + entry.key() + ": no reaction by that name, ignored"); continue; }
				DataReader own(entry.value(), "reactions." + entry.key(), problems);
				reaction->Read(own);
				reactions.push_back(std::move(reaction));
			}
		}
	}
	problems.Log(actorFile + " (reactions)");
	return true;
}

void BodyReactionSet::Start(const BodyBlow& blow, HitReaction::Kind kind)
{
	for (const std::unique_ptr<IActorBodyReaction>& reaction : reactions) reaction->Start(blow, kind);
}

void BodyReactionSet::Apply(const BodyReactionFrame& frame)
{
	for (const std::unique_ptr<IActorBodyReaction>& reaction : reactions) reaction->Apply(frame);
}

void BodyReactionSet::ApplyClip(Skeleton& skeleton, HitReaction::Kind kind, float progress)
{
	for (const std::unique_ptr<IActorBodyReaction>& reaction : reactions) reaction->ApplyClip(skeleton, kind, progress);
}

int BodyReactionSet::ClipFrames(HitReaction::Kind kind) const
{
	int frames = 1;
	for (const std::unique_ptr<IActorBodyReaction>& reaction : reactions) frames = (std::max)(frames, reaction->ClipFrames(kind));
	return frames;
}

void BodyReactionSet::DrawTuningUI()
{
	// live: the next hit uses them; the actor file stays as it is
	ImGui::SliderFloat("Side blow swing deg", &sideSwingDegrees, 0.0f, kSideSwingMax);
	for (const std::unique_ptr<IActorBodyReaction>& reaction : reactions) reaction->DrawTuningUI();
}
