#include "Task.h"
#include <map>

namespace
{
	// a function-local map: registration order never depends on static initialisation order
	std::map<std::string, TaskRegistry::Factory>& Factories()
	{
		static std::map<std::string, TaskRegistry::Factory> factories;
		return factories;
	}
}

void TaskRegistry::Register(const std::string& id, Factory factory) { Factories()[id] = factory; }

bool TaskRegistry::Has(const std::string& id) { return Factories().count(id) != 0; }

std::unique_ptr<Task> TaskRegistry::Create(const std::string& id)
{
	auto it = Factories().find(id);
	return it == Factories().end() ? nullptr : it->second();
}

std::vector<std::string> TaskRegistry::Ids()
{
	std::vector<std::string> ids;
	for (const auto& [id, factory] : Factories()) ids.push_back(id);
	return ids;
}
