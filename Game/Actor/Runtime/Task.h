#pragma once
#include "../../../Engine/Library/nlohmann/json_fwd.hpp"
#include "ParamTable.h"
#include <memory>
#include <string>
#include <vector>

inline constexpr const char* kTaskLabel = "Task";
inline constexpr const char* kTaskFileKey = "task";
inline constexpr const char* kTodoTaskId = "TODO";

class ActorRuntime;

struct TaskContext
{
	ActorRuntime& actor;
	ParamTable& state;
	float deltaTime;
};

class Task
{
public:
	virtual ~Task() = default;
	virtual void Configure(const nlohmann::json& tuning, const std::vector<ParamDecl>& schema, ParamTable& instance,
		std::vector<std::string>& problems) { (void)tuning; (void)schema; (void)instance; (void)problems; }
	virtual void Bind(ActorRuntime& actor, std::vector<std::string>& problems) { (void)actor; (void)problems; }
	virtual void Enter(TaskContext& ctx) { (void)ctx; }
	virtual void Update(TaskContext& ctx) { (void)ctx; }
	virtual void Exit(TaskContext& ctx) { (void)ctx; }
	virtual bool Done() const { return false; }
};

class TaskRegistry
{
public:
	using Factory = std::unique_ptr<Task>(*)();
	static void Register(const std::string& id, Factory factory);
	static bool Has(const std::string& id);
	static std::unique_ptr<Task> Create(const std::string& id);
	static std::vector<std::string> Ids();
	static void RegisterGameTasks();
};
