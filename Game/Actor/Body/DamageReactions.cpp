#include "DamageReactions.h"
#include "../Runtime/Actor.h"
#include "../../../Engine/pch.h"

void DamageReactions::Bind(Actor& actor, const Body& body, std::vector<std::string>& problems)
{
	m_actor = &actor;
	m_body = body;
	m_kinds.assign(actor.GetDamageReactionRules().size(), -1);
	for (size_t i = 0; i < actor.GetDamageReactionRules().size(); ++i)
	{
		const DamageReaction& entry = actor.GetDamageReactionRules()[i];
		const std::string where = "damageReactions[" + std::to_string(i) + "]";
		if (!entry.reaction.empty())
		{
			for (int kind = 0; kind < (int)HitReaction::Kind::Count; ++kind)
				if (entry.reaction == HitReaction::KindName((HitReaction::Kind)kind)) m_kinds[i] = kind;
			if (m_kinds[i] < 0) problems.push_back(where + ": unknown reaction \"" + entry.reaction + "\" (flinch, hurt, countered)");
		}
		if (!entry.replay.empty() && !m_body.hasTimeline(entry.replay))
			problems.push_back(where + ": \"replay\": \"" + entry.replay + "\" is not a timeline the body has");
	}
}

void DamageReactions::Run(const SignalBoard& board)
{
	if (m_actor == nullptr) return;
	for (size_t i = 0; i < m_actor->GetDamageReactionRules().size(); ++i)
	{
		const DamageReaction& entry = m_actor->GetDamageReactionRules()[i];
		if (!board.Has(entry.signal) || !m_actor->RowsHold(entry.when)) continue;
		std::wstring log = Debug::ToWideString((m_actor->GetId() + ": " + entry.signal).c_str());
		if (entry.post >= 0)
		{
			m_actor->Post(m_actor->MakeSignal(entry.post));
			log += L", posts " + Debug::ToWideString(m_actor->MakeSignal(entry.post).id.c_str());
		}
		if (m_kinds[i] >= 0)
		{
			m_body.startReaction((HitReaction::Kind)m_kinds[i]);
			log += L", reaction " + Debug::ToWideString(entry.reaction.c_str());
		}
		if (entry.counterFreeze)
		{
			m_body.startCounterFreeze();
			log += L", counter freeze";
		}
		if (!entry.replay.empty() && !m_body.isDead() && m_actor->RowsHold(entry.replayConditions))
		{
			m_body.replay(entry.replay);
			log += L", " + Debug::ToWideString(entry.replay.c_str()) + L" played again";
		}
		Debug::Log(log + L"\n");
	}
}
