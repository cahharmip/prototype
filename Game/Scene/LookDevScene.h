#pragma once
#include "DemoScene.h"

// Look-dev / effects test scene (ルックデブ): the fight's arena, lighting and fighters, but the enemy stands idle
// and nothing ends the run. Fire hits, tells, slow motion and the HUD layers by hand (F1 > Look-dev) and tune
// the look (F1 > Lighting, Render debug) in a fixed, repeatable situation. Same code as the fight, one flag.
class LookDevScene : public DemoScene
{
public:
	explicit LookDevScene(FightTuning& tuning) : DemoScene(tuning) { m_lookDev = true; }
};
