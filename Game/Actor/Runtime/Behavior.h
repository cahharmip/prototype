#pragma once
#include "Event.h"
#include "ParamTable.h"
#include "Task.h"
#include <memory>
#include <string>
#include <vector>

class ActorRuntime;

// D-01: a behavior is "when X, do Y". X = RequireTag rows, Y = a state (its Task) or data actions.
// A row list is true when EVERY row is true (Mecanim's condition list); an OR is two states.
// RequireTag groups (what a designer picks from):
//   input      "attack" is pressed (buffered) / held / released     only when the behavior has isReadInput (D-53)
//   attribute  hp <= 0                                               the value with effect modifiers on top
//              rage >= max                                           "value": "max" = the attribute's declared max
//   effect     adrenalineRush is on, or its stacks >= 3
//   current    the CURRENT state's instance param, e.g. canAction == true (a cancel window)
//   event      PerfectDodged is on the board this tick
//   taskDone   the current state's Task says it is done
//   mode       the tester mode rushGain is store (a switch the F1 panel flips; see ModeDecl in Actor.h)
//   hit        the hit reaching the body is a counterMove (only in "hitRules" / "staggerWhen": see IncomingHit)
// Everything is bound to an index at load (Q-12: ids, never display names), so a typo is a load problem.
struct RequireTag
{
	enum class Group { Input, Stat, Effect, Current, Event, TaskDone, Mode, Hit };
	enum class InputIs { Pressed, Held, Released };
	enum class Op { Eq, Ne, Lt, Le, Gt, Ge };
	Group group = Group::TaskDone;
	int index = -1;               // input action / attribute / effect / mode
	int option = -1;              // mode: the option the row asks for
	std::string id;               // event id, current-state param id, hit fact
	std::vector<int> currentSlot; // Current only: that param's slot in each state's schema (-1 = not declared there)
	InputIs inputIs = InputIs::Pressed;
	bool compare = false;         // attribute / current: compare with op + value; effect: compare stacks
	Op op = Op::Eq;
	float value = 0.0f;
	bool valueIsMax = false;      // attribute: compare with the attribute's own max ("value": "max"), never a copy of it
	bool expect = true;           // "not": true = the row holds when the thing is NOT so
	std::string text;             // how the why-not trace names it, e.g. "effect adrenalineRush stacks >= 3"
};

// What a "hit" row can ask about the hit reaching the body. It is in view only while the body classifies that hit
// (ActorRuntime::ClassifyHit); anywhere else no hit is in view and a "hit" row is false.
struct IncomingHit
{
	bool counterMove = false; // the attacker's move is a counter move (IAttacker::IsCounterAttack)
};

// Data actions (D-10: the inspector's actions are data; the Task owns enter / update / exit).
struct DataAction
{
	enum class Do { AddEffect, RemoveEffect, Post, Consume, SetParam, ClearInputBuffer };
	Do what = Do::ClearInputBuffer;
	int index = -1;          // effect / event decl / param slot in the state's schema
	std::string id;          // event id (Consume)
	bool toDirector = false; // Post: the Director's inbox instead of the actor's own board
	float value = 0.0f;      // SetParam
};

// A reaction: rows -> data actions inside a state, without changing state (S4: PerfectDodged -> AddEffect + Consume).
struct Reaction
{
	std::vector<RequireTag> when;
	std::vector<DataAction> actions;
};

struct StateDef
{
	std::string id;
	std::string name;
	int parent = -1;     // -1 = root. Nodes store their parent only (parent-only tree)
	bool group = false;  // a group is never a target itself: it matches only through one of its children
	std::string taskId;  // a registered Task, or kTodoTaskId
	std::unique_ptr<Task> task; // null = TODO: the selector logs "would enter" and skips it (D-05, D-10)
	std::vector<ParamDecl> ownParams;
	std::vector<ParamDecl> params; // the instance schema: the parents' params first, then its own (same id = override)
	std::vector<RequireTag> require;      // its own; the parents' rows must hold too
	// may the CURRENT leaf be left for a non-forced candidate? leaveKind Inherit = ask the parent; the root default
	// is Always. Rows = only while they hold (e.g. a cancel window). Never = only a forced state can take over.
	enum class Leave { Inherit, Always, Rows, Never };
	Leave leaveKind = Leave::Inherit;
	std::vector<RequireTag> leaveWhen;
	bool forced = false;      // ignores the current leaf's leave rule (Hurt, Dead)
	bool restartable = false; // may it be entered again while it is the current leaf (a combo, a re-dodge)
	bool final = false;       // once in, no selection ever again (Dead)
	bool consumesInput = false; // computed: a buffered input "pressed" row on it or a parent -> entering it uses the slot up
	// computed: it or a parent has a require row. A leaf with none (Neutral) is never picked by the selector:
	// it is reached only as the layer's initial state or its fallback (an exit). Otherwise it would match every
	// tick and take over any state the moment that state allows leaving.
	bool selectable = false;
	std::vector<RequireTag> exit;    // all true (or a taskDone row) -> the layer's fallback state. Empty = never by this route
	std::vector<DataAction> onEnter;
	std::vector<Reaction> reactions; // a group's reactions run for every leaf under it
};

struct LayerDef
{
	std::string id;
	std::string name;
	std::vector<StateDef> states; // file order = priority order (the first candidate wins)
	int initial = -1;
	int fallback = -1;            // "Neutral": where an exit goes
};

struct BehaviorDef
{
	bool isReadInput = false;
	std::vector<LayerDef> layers; // D-10: layers[] in the file, the runtime runs layers[0] only for now
};

// The runtime: ONE machine over layer 0's state tree, chosen by a hierarchical priority selector
// (プライオリティセレクタ, Halo 2 behavior-tree selector / Unreal StateTree selection). Per behavior tick:
//   1. reactions of the current leaf and its parents (rows -> data actions, the state stays)
//   2. selection, unless the current leaf is final: for each LEAF in file order that has rows (its own or a
//      parent's; a row-less leaf such as Neutral is reached only as initial / fallback) and whose rows all hold: it is the current leaf and not restartable -> stay, stop; refused by the current leaf's leave rule
//      (and not forced) -> next; a TODO -> log "would enter <state> (TODO)", next; else change to it, stop
//   3. nothing changed and the current leaf's exit rows all hold -> the fallback
//   4. the current Task's Update
// The why-not trace (D-11), when on, writes one structured line per candidate that did not win: which row was
// false and its value.
class Behavior
{
public:
	void Bind(ActorRuntime* actor, BehaviorDef* def) { m_actor = actor; m_def = def; }
	// every state's Task::Bind, once the actor has its body; before Start. Each problem line names its state
	void BindTasks(std::vector<std::string>& problems);
	bool Start(); // enters layer 0's initial state (false: no states, nothing runs, not an error in S2a)
	void Tick(float deltaTime);

	bool IsStarted() const { return m_current >= 0; }
	const StateDef* Current() const { return m_current >= 0 ? &Layer().states[m_current] : nullptr; }
	// a bool param of the current state (its own or its group's) is on; false when the state declares no such param
	bool CurrentParamOn(const std::string& paramId) const
	{
		const StateDef* state = Current();
		const int slot = state != nullptr ? ParamTable::FindIn(state->params, paramId) : -1;
		return slot >= 0 && slot < (int)m_instance.Size() && m_instance.Number(slot) != 0.0f;
	}
	int CurrentIndex() const { return m_current; }
	// the state left by the last change (the start state before any change): a Task's Enter asks whether it
	// follows itself (a combo's next hit)
	const StateDef* Previous() const { return m_previous >= 0 ? &Layer().states[m_previous] : nullptr; }
	ParamTable& Instance() { return m_instance; }
	int TickCount() const { return m_tick; }
	void SetTrace(bool on) { m_trace = on; }
	// headless --trace: the lines go into the tick log (comma-separated JSON objects) instead of the debug log
	void SetTraceSink(std::string* sink) { m_traceSink = sink; }
	bool TraceOn() const { return m_trace; }

	// for Tasks and the editor's sandbox
	bool TagTrue(const RequireTag& row, std::string* value = nullptr) const;
	bool AllTrue(const std::vector<RequireTag>& rows) const;
	// the hit the "hit" rows see; null = none in view (ActorRuntime::ClassifyHit sets it for its own call only)
	void SetIncomingHit(const IncomingHit* hit) { m_incomingHit = hit; }

private:
	LayerDef& Layer() const { return m_def->layers[0]; }
	bool Matches(int state, std::string* whyNot) const; // its rows and every parent's
	bool LeaveAllowed() const;                           // the current leaf's (or nearest parent's) leave rule
	void Change(int to);
	void RunActions(const std::vector<DataAction>& actions);
	void Trace(const StateDef& candidate, const std::string& why) const;

	ActorRuntime* m_actor = nullptr;
	BehaviorDef* m_def = nullptr;
	ParamTable m_instance;
	int m_current = -1;
	int m_previous = -1;
	int m_tick = 0;
	bool m_trace = false;
	std::string* m_traceSink = nullptr;
	const IncomingHit* m_incomingHit = nullptr;
	std::vector<bool> m_todoReported; // "would enter" once per time it becomes the winner, not every tick
	float m_deltaTime = 0.0f;
};
