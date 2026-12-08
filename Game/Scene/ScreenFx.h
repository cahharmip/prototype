#pragma once
#include "ScreenFxTuning.h"
#include "SlowWindow.h"
#include <string>
#include <vector>

struct ImDrawList;

class ScreenFx
{
public:
	void SetTuning(const ScreenFxTuning* tuning) { m_tune = tuning; }
	bool HasProfile(const std::string& id) const { return m_tune != nullptr && m_tune->FindScreenProfile(id) != nullptr; }

	void Play(const std::string& profile, const SlowWindow& window);
	void Stop(const std::string& profile);
	void PlayHurtFlash();

	void Update(float realDeltaTime);
	void Reset();

	float GetSaturation() const;
	EdgeEcho GetEcho() const;
	void DrawHud(ImDrawList* dl, float width, float height) const;
	void DrawDebugUI() const;

private:
	struct Told
	{
		SlowWindow window;
		float time = 0.0f;
	};
	struct Running
	{
		std::string profile;
		std::vector<Told> told;
		float strength = 0.0f;
	};
	static void DrawEdgeBands(ImDrawList* dl, float width, float height, DirectX::XMFLOAT3 color, float alpha, float bandShare);

	const ScreenFxTuning* m_tune = nullptr;
	std::vector<Running> m_running;
	int m_hurtAge = -1;
	bool m_hurtFresh = false;
};
