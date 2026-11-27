#pragma once
#include "../../../Engine/Library/nlohmann/json_fwd.hpp"
#include "ParamTable.h"
#include <memory>
#include <string>
#include <vector>

// D-20: the C++ part a state runs is a "Task" (from UE5 StateTree). The Director may rename it, so the word lives
// HERE only: the type name below (rename it once, the compiler finds every use) and the two constants (what logs /
// the editor show, and the actor-file key). Nothing else spells it.
inline constexpr const char* kTaskLabel = "Task";   // logs, editor labels
inline constexpr const char* kTaskFileKey = "task"; // the behavior file's key on a state
inline constexpr const char* kTodoTaskId = "TODO";  // D-05: a wanted action no programmer has written yet

class ActorRuntime;

struct TaskContext
{
	ActorRuntime& actor;
	ParamTable& state; // this state's instance data (D-10: built on enter, dropped on exit)
	float deltaTime;   // seconds on the actor's clock
};

// D-10: the Task owns enter / update / exit; the inspector's actions (rows, data actions) stay data.
// Its tuning (designer-edited, from the state's "tuning" object) and its memory between enter and exit live in its
// own named structs (Q-01), never in loose members of the actor.
class Task
{
public:
	virtual ~Task() = default;
	// load time: read its tuning, bind its Param<T> handles against the state's schema. Every problem is one line;
	// the loader collects them with the file's other problems and refuses the file once (Q-13).
	virtual void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>& schema, ParamTable& instance,
		std::vector<std::string>& problems) { (void)tuning; (void)schema; (void)instance; (void)problems; }
	// once, when the actor has its body (before the behavior starts): check every name its tuning gives the body
	// (clip, collider, timeline, attribute ids), then build what it plays on it (timelines). An unknown name is one
	// line in `problems`: the actor is refused with the file's other problems and never starts (Q-13), so no
	// lookup by name can fail later, mid-fight. With a problem the Task builds nothing.
	virtual void Bind(ActorRuntime& actor, std::vector<std::string>& problems) { (void)actor; (void)problems; }
	virtual void Enter(TaskContext& ctx) { (void)ctx; }
	virtual void Update(TaskContext& ctx) { (void)ctx; }
	virtual void Exit(TaskContext& ctx) { (void)ctx; }
	// the "task done" row: the Task's own end (a recovery ran out). Asked after this tick's Update.
	virtual bool Done() const { return false; }
};

// The one registry: id (what the behavior file names) -> factory. Each new state adds ONE line to
// RegisterGameTasks (Game/Actor/Tasks/TaskList.cpp) and never edits another state's code (Q-04, D-34).
class TaskRegistry
{
public:
	using Factory = std::unique_ptr<Task>(*)();
	static void Register(const std::string& id, Factory factory);
	static bool Has(const std::string& id);
	static std::unique_ptr<Task> Create(const std::string& id); // null = unknown id
	static std::vector<std::string> Ids();
	static void RegisterGameTasks(); // once at start-up, before any actor file loads
};
