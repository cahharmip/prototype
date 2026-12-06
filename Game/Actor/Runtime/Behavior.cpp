#include "Behavior.h"
#include "Actor.h"
#include "../../../Engine/pch.h"
#include <cstdio>

namespace
{
	std::wstring Wide(const std::string& s) { return Debug::ToWideString(s.c_str()); }

	std::string Number(float v)
	{
		char buf[32];
		snprintf(buf, sizeof(buf), "%.4g", v);
		return buf;
	}

	bool Compare(float x, RequireTag::Op op, float value)
	{
		switch (op)
		{
		case RequireTag::Op::Eq: return x == value;
		case RequireTag::Op::Ne: return x != value;
		case RequireTag::Op::Lt: return x < value;
		case RequireTag::Op::Le: return x <= value;
		case RequireTag::Op::Gt: return x > value;
		default: return x >= value;
		}
	}
}

void Behavior::BindTasks(std::vector<std::string>& problems)
{
	if (m_def == nullptr || m_def->layers.empty()) return;
	for (StateDef& s : Layer().states)
	{
		if (!s.task) continue;
		std::vector<std::string> taskProblems;
		s.task->Bind(*m_actor, taskProblems);
		for (const std::string& p : taskProblems) problems.push_back("behavior state \"" + s.id + "\" (" + kTaskLabel + " " + s.taskId + "): " + p);
	}
}

bool Behavior::Start()
{
	if (m_def == nullptr || m_def->layers.empty()) return false;
	LayerDef& layer = Layer();
	m_todoReported.assign(layer.states.size(), false);
	if (layer.initial < 0) return false;
	StateDef& s = layer.states[layer.initial];
	if (!s.task)
	{
		Debug::Log(L"Behavior " + Wide(m_actor->id) + L": would enter " + Wide(s.id) + L" (" + Wide(kTodoTaskId) + L"), so nothing runs\n");
		return false;
	}
	m_current = layer.initial;
	m_previous = layer.initial;
	m_instance.Reset(&s.params);
	RunActions(s.onEnter);
	TaskContext ctx{ *m_actor, m_instance, 0.0f };
	s.task->Enter(ctx);
	return true;
}

void Behavior::Tick(float deltaTime)
{
	if (m_current < 0) return;
	++m_tick;
	m_deltaTime = deltaTime;
	LayerDef& layer = Layer();

	// 1. reactions: the current leaf's, then its parents' (a group's reaction covers every leaf under it)
	for (int s = m_current; s >= 0; s = layer.states[s].parent)
		for (const Reaction& r : layer.states[s].reactions)
			if (AllTrue(r.when)) RunActions(r.actions);

	// 2. selection
	bool changed = false;
	std::vector<bool> todoNow(layer.states.size(), false);
	if (!layer.states[m_current].final)
	{
		const bool leaveAllowed = LeaveAllowed();
		for (int i = 0; i < (int)layer.states.size(); ++i)
		{
			const StateDef& c = layer.states[i];
			if (c.group || !c.selectable) continue;
			std::string whyNot;
			if (!Matches(i, m_trace ? &whyNot : nullptr))
			{
				if (m_trace) Trace(c, whyNot);
				continue;
			}
			if (i == m_current && !c.restartable) break; // already here: stay (no re-enter)
			if (!c.forced && !leaveAllowed)
			{
				if (m_trace) Trace(c, "\"reason\":\"leave\",\"row\":\"the current state does not allow leaving now\"");
				continue;
			}
			if (!c.task)
			{
				todoNow[i] = true;
				if (!m_todoReported[i])
					Debug::Log(L"Behavior " + Wide(m_actor->id) + L": would enter " + Wide(c.id) + L" (" + Wide(kTodoTaskId) + L"), skipped\n");
				if (m_trace) Trace(c, "\"reason\":\"todo\",\"row\":\"no Task yet\"");
				continue;
			}
			Change(i);
			changed = true;
			break;
		}

		// 3. exit rows -> the fallback
		const StateDef& cur = layer.states[m_current];
		if (!changed && !cur.exit.empty() && layer.fallback >= 0 && AllTrue(cur.exit))
		{
			StateDef& fb = layer.states[layer.fallback];
			if (fb.task) Change(layer.fallback);
			else
			{
				todoNow[layer.fallback] = true;
				if (!m_todoReported[layer.fallback])
					Debug::Log(L"Behavior " + Wide(m_actor->id) + L": would enter " + Wide(fb.id) + L" (" + Wide(kTodoTaskId) + L"), skipped\n");
			}
		}
	}
	m_todoReported = todoNow;

	// 4. the current Task
	if (StateDef& cur = layer.states[m_current]; cur.task)
	{
		TaskContext ctx{ *m_actor, m_instance, deltaTime };
		cur.task->Update(ctx);
	}
}

bool Behavior::Matches(int state, std::string* whyNot) const
{
	const LayerDef& layer = Layer();
	for (int s = state; s >= 0; s = layer.states[s].parent)
	{
		const std::vector<RequireTag>& rows = layer.states[s].require;
		for (size_t r = 0; r < rows.size(); ++r)
		{
			std::string value;
			if (TagTrue(rows[r], whyNot != nullptr ? &value : nullptr)) continue;
			if (whyNot != nullptr)
				*whyNot = "\"reason\":\"row\",\"in\":\"" + layer.states[s].id + "\",\"index\":" + std::to_string(r) + ",\"row\":\"" + rows[r].text +
				"\",\"value\":\"" + value + "\"";
			return false;
		}
	}
	return true;
}

bool Behavior::LeaveAllowed() const
{
	const LayerDef& layer = Layer();
	for (int s = m_current; s >= 0; s = layer.states[s].parent)
	{
		const StateDef& d = layer.states[s];
		switch (d.leaveKind)
		{
		case StateDef::Leave::Inherit: continue;
		case StateDef::Leave::Always: return true;
		case StateDef::Leave::Never: return false;
		case StateDef::Leave::Rows: return AllTrue(d.leaveWhen);
		}
	}
	return true;
}

bool Behavior::AllTrue(const std::vector<RequireTag>& rows) const
{
	for (const RequireTag& row : rows) if (!TagTrue(row)) return false;
	return true;
}

bool Behavior::TagTrue(const RequireTag& row, std::string* value) const
{
	bool v = false;
	switch (row.group)
	{
	case RequireTag::Group::Input:
	{
		const InputActionSet& in = m_actor->input;
		// "pressed": a buffered action is read from the buffer slot (a press a little early still counts); an action
		// with bufferFrames 0 never enters the slot, so for it "pressed" means pressed on this tick
		if (row.inputIs == RequireTag::InputIs::Pressed)
			v = in.Defs()[row.index].bufferFrames > 0 ? in.Buffered(row.index) : in.PressedNow(row.index);
		else v = row.inputIs == RequireTag::InputIs::Held ? in.Held(row.index) : in.Released(row.index);
		if (value) *value = v ? "yes" : "no";
		break;
	}
	case RequireTag::Group::Stat:
	{
		const float x = m_actor->stats.Value(row.index);
		v = Compare(x, row.op, row.valueIsMax ? m_actor->stats.Max(row.index) : row.value);
		if (value) *value = Number(x);
		break;
	}
	case RequireTag::Group::Effect:
	{
		const int stacks = m_actor->effects.Stacks(row.index);
		v = row.compare ? Compare((float)stacks, row.op, row.value) : stacks > 0;
		if (value) *value = "stacks " + std::to_string(stacks);
		break;
	}
	case RequireTag::Group::Current:
	{
		const int slot = m_current >= 0 ? row.currentSlot[m_current] : -1;
		if (slot < 0 || slot >= (int)m_instance.Size())
		{
			v = false;
			if (value) *value = "the current state has no such param";
			// "not" on a param the current state does not have is still false: absent is never a yes
			return false;
		}
		const float x = m_instance.Number(slot);
		v = Compare(x, row.op, row.value);
		if (value) *value = Number(x);
		break;
	}
	case RequireTag::Group::Event:
		v = m_actor->events.Has(row.id);
		if (value) *value = v ? "on the board" : "not on the board";
		break;
	case RequireTag::Group::TaskDone:
	{
		const StateDef* cur = Current();
		v = cur != nullptr && cur->task && cur->task->Done();
		if (value) *value = v ? "done" : "not done";
		break;
	}
	case RequireTag::Group::Mode:
		v = m_actor->modes.Choice(row.index) == row.option;
		if (value) *value = m_actor->modes.Chosen(row.index).id;
		break;
	case RequireTag::Group::Hit:
		// counterMove is the only hit fact today (the loader refuses any other)
		v = m_incomingHit != nullptr && m_incomingHit->counterMove;
		if (value) *value = m_incomingHit == nullptr ? "no hit in view" : v ? "yes" : "no";
		break;
	}
	return v == row.expect;
}

void Behavior::Change(int to)
{
	LayerDef& layer = Layer();
	StateDef& from = layer.states[m_current];
	if (from.task)
	{
		TaskContext ctx{ *m_actor, m_instance, m_deltaTime };
		from.task->Exit(ctx);
	}
	m_previous = m_current;
	m_current = to;
	StateDef& next = layer.states[to];
	Debug::Log(L"Behavior " + Wide(m_actor->id) + L": " + Wide(from.id) + L" -> " + Wide(next.id) + L"\n");
	// a fresh instance: the old state's values are dropped (D-10). A restart keeps only the params declared
	// keepOnRestart (same schema, same slots)
	std::vector<std::pair<int, float>> kept;
	if (to == m_previous)
		for (int i = 0; i < (int)m_instance.Size(); ++i)
			if (next.params[i].keepOnRestart) kept.push_back({ i, m_instance.Number(i) });
	m_instance.Reset(&next.params);
	for (const auto& [slot, value] : kept) m_instance.SetNumber(slot, value);
	if (next.consumesInput) m_actor->input.Consume(); // the press that chose it is used up (one press, one action)
	RunActions(next.onEnter);
	TaskContext ctx{ *m_actor, m_instance, m_deltaTime };
	next.task->Enter(ctx);
}

void Behavior::RunActions(const std::vector<DataAction>& actions)
{
	for (const DataAction& a : actions)
	{
		switch (a.what)
		{
		case DataAction::Do::AddEffect: m_actor->effects.Add(a.index); break;
		case DataAction::Do::RemoveEffect: m_actor->effects.Remove(a.index); break;
		case DataAction::Do::Post:
		{
			Event e = m_actor->eventDecls[a.index].Make({ m_actor->body, nullptr, {}, 0.0f });
			if (a.toDirector) { if (m_actor->directorInbox != nullptr) m_actor->directorInbox->Post(e); }
			else m_actor->events.Post(e);
			break;
		}
		case DataAction::Do::Consume: m_actor->events.Consume(a.id); break;
		case DataAction::Do::SetParam: if (a.index >= 0 && a.index < (int)m_instance.Size()) m_instance.SetNumber(a.index, a.value); break;
		case DataAction::Do::ClearInputBuffer: m_actor->input.Consume(); break;
		}
	}
}

void Behavior::Trace(const StateDef& candidate, const std::string& why) const
{
	const StateDef* cur = Current();
	if (m_traceSink != nullptr)
	{
		*m_traceSink += std::string(m_traceSink->empty() ? "" : ",") + "{\"actor\":\"" + m_actor->id + "\",\"current\":\"" +
			(cur != nullptr ? cur->id : std::string("-")) + "\",\"candidate\":\"" + candidate.id + "\"," + why + "}";
		return;
	}
	Debug::Log(L"WHYNOT {\"tick\":" + std::to_wstring(m_tick) + L",\"actor\":\"" + Wide(m_actor->id) + L"\",\"current\":\"" +
		Wide(cur != nullptr ? cur->id : std::string("-")) + L"\",\"candidate\":\"" + Wide(candidate.id) + L"\"," + Wide(why) + L"}\n");
}
