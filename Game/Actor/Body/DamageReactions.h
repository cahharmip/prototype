#pragma once
#include "../../GameObject/HitReaction.h"
#include <functional>
#include <string>
#include <vector>

class ActorRuntime;
class SignalBoard;

class DamageReactions
{
public:
	struct Body
	{
		std::function<void(HitReaction::Kind kind)> startReaction;
		std::function<void()> startCounterFreeze;
		std::function<bool(const std::string& timeline)> hasTimeline;
		std::function<void(const std::string& timeline)> replay;
		std::function<bool()> isDead;
	};

	void Bind(ActorRuntime& actor, const Body& body, std::vector<std::string>& problems);
	void Run(const SignalBoard& board);

private:
	ActorRuntime* m_actor = nullptr;
	Body m_body;
	std::vector<int> m_kinds;
};
