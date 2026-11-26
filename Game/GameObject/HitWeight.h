#pragma once
// F07 hit weight (ヒットウェイト): which row of FightTuning::weights a hit uses (hit stop, shake, rumble, sound
// layers, sparks, twist). Its own header so an attacker can name its weight without the tuning struct.
namespace HitWeight
{
	enum Index : int { Light, Medium, Heavy, Counter, Finisher, kCount };
}
