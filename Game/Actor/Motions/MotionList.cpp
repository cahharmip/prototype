#include "../Runtime/Motion.h"
#include <utility>

// The registry's one list: a motion is ONE line here, its id and the motion its file makes, declared in place
// (no shared header to edit: a new motion file in this folder is compiled by the project's Motions\*.cpp wildcard).
// Several ids may run the same motion: a file names the one that says what its window is for. Ids made by the same
// motion share its memory key, so on one body they share one state (one body has one turn).
namespace
{
	void Add(const char* id, MotionDef def) { def.id = id; MotionRegistry::Register(std::move(def)); }
}

void MotionRegistry::RegisterGameMotions()
{
	{ MotionDef MakeTwistWarpMotion(); Add("swipe", MakeTwistWarpMotion()); }
	{ MotionDef MakeTwistLandMotion(); Add("swipeLand", MakeTwistLandMotion()); }
	{ MotionDef MakeFaceLandMotion(); Add("comboReach", MakeFaceLandMotion()); }
	{ MotionDef MakeFaceLandMotion(); Add("hookReach", MakeFaceLandMotion()); }
	{ MotionDef MakeFaceLandMotion(); Add("thrustReach", MakeFaceLandMotion()); }
	{ MotionDef MakeFaceLandMotion(); Add("punchReach", MakeFaceLandMotion()); }
	{ MotionDef MakeFaceLandMotion(); Add("closeReach", MakeFaceLandMotion()); }
	{ MotionDef MakeLeapPullMotion(); Add("leapPull", MakeLeapPullMotion()); }
}
