#include "Motion.h"
#include <algorithm>

namespace
{
	// a function-local list: registration order never depends on static initialisation order
	std::vector<MotionDef>& Motions()
	{
		static std::vector<MotionDef> motions;
		return motions;
	}
}

const char* MotionNumberKey(MotionNumber n)
{
	switch (n)
	{
	case MotionNumber::Reach: return "reach";
	case MotionNumber::WarpGain: return "warpGain";
	default: return "maxStep";
	}
}

bool MotionDef::Reads(MotionNumber n) const { return std::find(reads.begin(), reads.end(), n) != reads.end(); }

void MotionRegistry::Register(MotionDef def)
{
	// registered again (a second start-up): the newer one replaces it in place, the order stays
	for (MotionDef& m : Motions())
		if (m.id == def.id) { m = std::move(def); return; }
	Motions().push_back(std::move(def));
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
