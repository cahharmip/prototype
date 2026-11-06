#pragma once
#include "Component.h"
#include "StateNode.h"
#include <unordered_map>
#include <string>
#include <vector>
#include <type_traits>

template <class Tstate> //Tstate is enum that contain state name
class StateMachine : public Component
{
	static_assert(std::is_enum<Tstate>::value, "StateMachine<Tstate>: Tstate must be an enum");

public:
	using Condition = typename StateNode<Tstate>::Condition;

	void AddState(Tstate newState, StateNode<Tstate> newNode);
	void AddAnyTransition(Tstate toState, Condition condition);

	void Start(Tstate startState);
	void Update(float deltaTime) override;

	Tstate GetCurrentState() const { return m_current_state; }
	Tstate GetPreviousState() const { return m_previous_state; } //for debug logs only
	bool IsStarted() const { return m_started; }
private:
	void ChangeState(Tstate toState);
	bool HasState(Tstate state) const { return m_state_map.find(state) != m_state_map.end(); }
	void ValidateTransition() const;

	struct AnyTransition
	{
		Tstate toState;
		Condition condition;
	};
	
	Tstate m_current_state{};
	Tstate m_previous_state{};
	bool m_started = false;
	std::unordered_map<Tstate, StateNode<Tstate>> m_state_map;
	std::vector<AnyTransition> m_any_transitions;
};

template<class Tstate>
inline void StateMachine<Tstate>::AddState(Tstate newState, StateNode<Tstate> newNode)
{
	auto [it, inserted] = m_state_map.emplace(newState, std::move(newNode));
	if (!inserted) Debug::Log(L"StateMachine: Add duplicate state name" + it->second.GetName());
}

template<class Tstate>
inline void StateMachine<Tstate>::AddAnyTransition(Tstate toState, Condition condition)
{
	m_any_transitions.push_back({ toState, std::move(condition) });
}

template<class Tstate>
inline void StateMachine<Tstate>::Start(Tstate startState)
{
	ValidateTransition();

	if (!HasState(startState))
	{
		Debug::Log(L"StateMachine: start state was never added\n");
		return;
	}

	m_current_state = startState;
	m_previous_state = startState;
	m_started = true;
	m_state_map.at(m_current_state).Enter();
}

template<class Tstate>
inline void StateMachine<Tstate>::Update(float deltaTime)
{
	if (!m_started) return;

	bool isChanged = false;
	for (const AnyTransition& t : m_any_transitions)
	{
		if (t.toState == m_current_state) continue;
		if (t.condition && t.condition())
		{
			ChangeState(t.toState);
			isChanged = true;
			break;
		}
	}

	if (!isChanged)
	{
		for (const auto& t : m_state_map.at(m_current_state).GetTransitions())
		{
			if (t.condition && t.condition())
			{
				ChangeState(t.toState);
				break;
			}
		}
	}

	m_state_map.at(m_current_state).Update(deltaTime);
} 

template<class Tstate>
inline void StateMachine<Tstate>::ChangeState(Tstate toState)
{
	if (!HasState(toState))
	{
		Debug::Log(L"StateMachine: transition to a state that was never added, ignored\n");
		return;
	}

	StateNode<Tstate>& fromState = m_state_map.at(m_current_state);
	fromState.Exit();

	m_previous_state = m_current_state;
	m_current_state = toState;

	StateNode<Tstate>& nextState = m_state_map.at(m_current_state);
	Debug::Log(L"StateMachine: " + fromState.GetName() + L" -> " + nextState.GetName() + L"\n");
	nextState.Enter();
}

template<class Tstate>
inline void StateMachine<Tstate>::ValidateTransition() const
{
	for (const auto& [id, node] : m_state_map)
	{
		for (const auto& t : node.GetTransitions())
		{
			if (!HasState(t.toState))
			{
				Debug::Log(L"StateMachine: " + node.GetName() + L" has a transition to a missing state\n");
			}
		}
	}
	for (const AnyTransition& t : m_any_transitions)
	{
		if (!HasState(t.toState))
		{
			Debug::Log(L"StateMachine: an Any State transition points to a missing state\n");
		}
	}
}
