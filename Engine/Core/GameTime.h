#pragma once

class GameTime
{
public:
	static float GetTimeScale() { return s_timeScale; }
	static void SetTimeScale(float scale) { s_timeScale = scale; }
private:
	static inline float s_timeScale = 1.0f;
};