#pragma once
#include <string>
#include <vector>
#include <functional>

template <class Tstate>
class StateNode
{
public:
	using Condition = std::function<bool()>;
	using OnEnterFunc = std::function<void()>;
	using OnUpdateFunc = std::function<void(float deltaTime)>;
	using OnExitFunc = std::function<void()>;

	struct Transition
	{
		Tstate toState;
		Condition condition;
	};

	StateNode() = default;
	explicit StateNode(std::wstring name) : m_name(std::move(name)) {}

	/// <summary>
	/// Using the order as a priority. First trasition whose condition met (is true) win.
	/// </summary>
	void AddTransition(Tstate toState, Condition condition) { m_transition_list.push_back({ toState, std::move(condition) }); }

	void SetOnEnter(OnEnterFunc func) { onEnter = std::move(func); }
	void SetOnUpdate(OnUpdateFunc func) { onUpdate = std::move(func); }
	void SetOnExit(OnExitFunc func) { onExit = std::move(func); }

	void Enter() { if (onEnter) onEnter(); }
	void Update(float deltaTime) { if (onUpdate) onUpdate(deltaTime); }
	void Exit() { if (onExit) onExit(); }

	const std::wstring& GetName() const { return m_name; }
	const std::vector<Transition>& GetTransitions() const { return m_transition_list; }
private:
	std::wstring m_name;
	std::vector<Transition> m_transition_list;
	OnEnterFunc onEnter = nullptr;
	OnUpdateFunc onUpdate = nullptr;
	OnExitFunc onExit = nullptr;

};
