#include "../Runtime/Motion.h"
#include <utility>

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
