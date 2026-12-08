#pragma once
#include "Signal.h"
#include "ParamTable.h"
#include "Task.h"
#include <memory>
#include <string>
#include <vector>

class EffectSet;

class Actor;

struct RequireTag
{
	enum class Group { Input, Stat, Effect, Current, Signal, TaskDone, Mode, Hit };
	enum class InputIs { Pressed, Held, Released };
	enum class Op { Eq, Ne, Lt, Le, Gt, Ge };
	Group group = Group::TaskDone;
	int index = -1;
	int option = -1;
	std::string id;
	std::vector<int> currentSlot;
	InputIs inputIs = InputIs::Pressed;
	bool compare = false;
	Op op = Op::Eq;
	float value = 0.0f;
	bool valueIsMax = false;
	bool expect = true;
	std::string text;
};

struct IncomingHit
{
	bool counterMove = false;
};

struct DataAction
{
	enum class Do { AddEffect, RemoveEffect, Post, Consume, SetParam, ClearInputBuffer };
	Do what = Do::ClearInputBuffer;
	int index = -1;
	std::string id;
	bool toDirector = false;
	float value = 0.0f;
};

struct Reaction
{
	std::vector<RequireTag> when;
	std::vector<DataAction> actions;
};

struct StateDef
{
	std::string id;
	std::string name;
	int parent = -1;
	bool group = false;
	std::string taskId;
	std::unique_ptr<Task> task;
	std::vector<ParamDecl> ownParams;
	std::vector<ParamDecl> params;
	std::vector<RequireTag> require;
	enum class Leave { Inherit, Always, Rows, Never };
	Leave leaveKind = Leave::Inherit;
	std::vector<RequireTag> leaveConditions;
	bool forced = false;
	bool restartable = false;
	bool final = false;
	bool consumesInput = false;
	bool selectable = false;
	std::vector<RequireTag> exitGuard;
	std::vector<DataAction> onEnter;
	std::vector<Reaction> reactions;
};

struct LayerDef
{
	std::string id;
	std::string name;
	std::vector<StateDef> states;
	int initial = -1;
	int fallback = -1;
};

struct BehaviorDef
{
	bool isReadInput = false;
	std::vector<LayerDef> layers;
};

class Behavior
{
public:
	void Bind(Actor* actor, BehaviorDef* def, SignalBoard* board, EffectSet* effects)
	{
		m_actor = actor;
		m_def = def;
		m_board = board;
		m_effects = effects;
	}
	void BindTasks(std::vector<std::string>& problems);
	bool Start();
	void Tick(float deltaTime);

	bool IsStarted() const { return m_current >= 0; }
	const StateDef* GetCurrent() const { return m_current >= 0 ? &GetLayer().states[m_current] : nullptr; }
	bool CurrentParamOn(const std::string& paramId) const
	{
		const StateDef* state = GetCurrent();
		const int slot = state != nullptr ? ParamTable::FindIn(state->params, paramId) : -1;
		return slot >= 0 && slot < (int)m_instance.GetSize() && m_instance.Number(slot) != 0.0f;
	}
	int GetCurrentIndex() const { return m_current; }
	const StateDef* GetPrevious() const { return m_previous >= 0 ? &GetLayer().states[m_previous] : nullptr; }
	ParamTable& GetInstance() { return m_instance; }
	int GetTickCount() const { return m_tick; }
	void SetTrace(bool on) { m_trace = on; }
	void SetTraceSink(std::string* sink) { m_traceSink = sink; }
	bool TraceOn() const { return m_trace; }

	bool TagTrue(const RequireTag& row, std::string* value = nullptr) const;
	bool AllTrue(const std::vector<RequireTag>& rows) const;
	void SetIncomingHit(const IncomingHit* hit) { m_incomingHit = hit; }

private:
	LayerDef& GetLayer() const { return m_def->layers[0]; }
	bool Matches(int state, std::string* whyNot) const;
	bool LeaveAllowed() const;
	void Change(int to);
	void RunActions(const std::vector<DataAction>& actions);
	void Trace(const StateDef& candidate, const std::string& why) const;

	Actor* m_actor = nullptr;
	SignalBoard* m_board = nullptr;
	EffectSet* m_effects = nullptr;
	BehaviorDef* m_def = nullptr;
	ParamTable m_instance;
	int m_current = -1;
	int m_previous = -1;
	int m_tick = 0;
	bool m_trace = false;
	std::string* m_traceSink = nullptr;
	const IncomingHit* m_incomingHit = nullptr;
	std::vector<bool> m_todoReported;
	float m_deltaTime = 0.0f;
};
