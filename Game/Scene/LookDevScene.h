#pragma once
#include "DemoScene.h"

class LookDevScene : public DemoScene
{
public:
	explicit LookDevScene(FightTuning& tuning) : DemoScene(tuning) { m_lookDev = true; }
};
