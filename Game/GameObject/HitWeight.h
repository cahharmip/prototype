#pragma once
// Hit weight: which row of HitVfxTuning::rows a hit uses (today its VFX; later it can add hit stop, shake, sound).
// Its own header so an attacker can name its weight without the tuning struct.
namespace HitWeight
{
	enum Index : int { Light, Medium, Heavy, Counter, Finisher, kCount };
}
