#include "Motion.h"
#include "../../../Engine/pch.h"
#include <algorithm>
#include <cassert>

namespace
{
	// a function-local list: registration order never depends on static initialisation order
	std::vector<MotionDef>& Motions()
	{
		static std::vector<MotionDef> motions;
		return motions;
	}
}

MotionState* MotionMemory::Find(const std::string& key)
{
	auto it = m_states.find(key);
	return it == m_states.end() ? nullptr : it->second.get();
}

MotionState* MotionMemory::Add(const std::string& key, std::unique_ptr<MotionState> state)
{
	return (m_states[key] = std::move(state)).get();
}

bool MotionDef::Reads(MotionNumber n) const { return std::find(reads.begin(), reads.end(), n) != reads.end(); }

MotionState& MotionDef::StateOn(MotionOwner& owner) const
{
	MotionMemory& memory = owner.Memory();
	if (MotionState* state = memory.Find(MemoryKey())) return *state;
	return *memory.Add(MemoryKey(), newState());
}

bool MotionRegistry::Register(MotionDef def)
{
	// a broken registration is a programmer's mistake: said once by name and kept out, so no file can bind to it
	std::string problem;
	if (def.id.empty()) problem = "an empty id";
	else if (def.apply == nullptr || def.reset == nullptr || def.newState == nullptr) problem = "a missing apply / reset / newState function";
	else if (Find(def.id) != nullptr) problem = "an id already registered";
	if (!problem.empty())
	{
		Debug::Log(L"MOTION REFUSED \"" + Debug::ToWideString(def.id.c_str()) + L"\": " + Debug::ToWideString(problem.c_str()) + L"\n");
		assert(false && "MotionRegistry::Register refused a motion (see the log)");
		return false;
	}
	Motions().push_back(std::move(def));
	return true;
}

const MotionDef* MotionRegistry::Find(const std::string& id)
{
	for (const MotionDef& m : Motions())
		if (m.id == id) return &m;
	return nullptr;
}

std::vector<std::string> MotionRegistry::Ids()
{
	std::vector<std::string> ids;
	for (const MotionDef& m : Motions()) ids.push_back(m.id);
	return ids;
}

std::vector<std::string> MotionRegistry::IdsFor(bool bodyTurns)
{
	std::vector<std::string> ids;
	for (const MotionDef& m : Motions()) if (bodyTurns || !m.turns) ids.push_back(m.id);
	return ids;
}
