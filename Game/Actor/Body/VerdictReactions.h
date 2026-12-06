#pragma once
#include "../../GameObject/HitReaction.h"
#include <functional>
#include <string>
#include <vector>

class ActorRuntime;
class EventBoard;

// What a body does with the Status resolver's verdict on last tick's hits, at the start of its update: its actor
// file's "verdictReactions", every entry whose verdict event is on the body's board and whose rows hold, in file
// order. An entry starts a body reaction, may put the body in its counter hold, post an event for its behavior, and
// play the clip it is already reacting in again from the start.
class VerdictReactions
{
public:
	// what the body does for an entry: its own parts do the work
	struct Body
	{
		std::function<void(HitReaction::Kind kind)> startReaction;
		std::function<void()> startCounterHold;
		std::function<bool(const std::string& timeline)> hasTimeline;
		std::function<void(const std::string& timeline)> replay;
		std::function<bool()> isDead; // a dead body replays nothing
	};

	// once, when the body has its actor: every name an entry gives the body is one it has (one line per problem)
	void Bind(ActorRuntime& actor, const Body& body, std::vector<std::string>& problems);
	// the verdicts on the body's board this tick
	void Run(const EventBoard& verdicts);

private:
	ActorRuntime* m_actor = nullptr;
	Body m_body;
	std::vector<int> m_kinds; // per entry: its reaction kind, -1 = none
};
