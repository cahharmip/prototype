#include "ScreenFx.h"
#include "../../Engine/Library/imgui/imgui.h"
#include <algorithm>

using ScreenProfile = ScreenFxTuning::ScreenProfile;

namespace
{
	void Refuse(const char* action, const std::string& profile)
	{
		Debug::Log(std::wstring(L"SCREENFX REFUSED ") + Debug::ToWideString(action) + L" \"" + Debug::ToWideString(profile.c_str()) +
			L"\": no such profile in fight.json screenProfiles (nothing plays)\n");
	}
}

void ScreenFx::Play(const std::string& profile, const SlowWindow& window)
{
	if (!HasProfile(profile)) { Refuse("Play", profile); return; }
	for (Running& r : m_running)
		if (r.profile == profile)
		{
			// a new window next to the ones still on: the look keeps its strength (no pop) and follows the strongest,
			// so a short tell inside an open one (a dodge inside a Fury) can't end it early
			r.told.push_back(Told{ window });
			return;
		}
	m_running.push_back(Running{ profile, { Told{ window } } });
}

void ScreenFx::Stop(const std::string& profile)
{
	if (!HasProfile(profile)) { Refuse("Stop", profile); return; }
	for (Running& r : m_running)
		if (r.profile == profile) std::erase_if(r.told, [](const Told& t) { return t.window.UntilStop(); });
}

void ScreenFx::PlayHurtFlash()
{
	m_hurtAge = 0;
	m_hurtFresh = true;
}

void ScreenFx::Update(float realDeltaTime)
{
	for (Running& r : m_running)
	{
		const ScreenProfile* p = m_tune != nullptr ? m_tune->FindScreenProfile(r.profile) : nullptr;
		if (p == nullptr)
		{
			// the tuning was reloaded without it: say so once, and let it go now (nothing to ease with)
			Debug::Log(L"SCREENFX: profile \"" + Debug::ToWideString(r.profile.c_str()) + L"\" is gone from fight.json (reloaded): it stops now\n");
			r.told.clear();
			r.strength = 0.0f;
			continue;
		}
		float target = 0.0f;
		for (Told& t : r.told)
		{
			t.time += realDeltaTime;
			float release = 0.0f;
			switch (t.window.At(t.time, release))
			{
			case SlowWindow::Phase::Hold: target = 1.0f; break;
			case SlowWindow::Phase::Release: target = (std::max)(target, 1.0f - release); break;
			default: break;
			}
		}
		std::erase_if(r.told, [](const Told& t) { return !t.window.UntilStop() && t.time >= t.window.End(); });
		// fixed steps per tick (frames, not seconds), so the ease is the same at any frame rate
		const float step = 1.0f / (float)(std::max)(1, target > r.strength ? p->inFrames : p->outFrames);
		r.strength = target > r.strength ? (std::min)(target, r.strength + step) : (std::max)(target, r.strength - step);
	}
	// a profile is done once its look is gone and no window is left
	std::erase_if(m_running, [](const Running& r) { return r.told.empty() && r.strength <= 0.0f; });

	if (m_hurtFresh) m_hurtFresh = false; // the tick it was told on shows the peak
	else if (m_hurtAge >= 0 && m_tune != nullptr && ++m_hurtAge > m_tune->hurtFlashFrames) m_hurtAge = -1;
}

void ScreenFx::Reset()
{
	m_running.clear();
	m_hurtAge = -1;
	m_hurtFresh = false;
}

float ScreenFx::Saturation() const
{
	float s = 1.0f;
	for (const Running& r : m_running)
		if (const ScreenProfile* p = m_tune != nullptr ? m_tune->FindScreenProfile(r.profile) : nullptr)
			s = (std::min)(s, 1.0f + (p->saturation - 1.0f) * r.strength);
	return s;
}

EdgeEcho ScreenFx::Echo() const
{
	// one echo pass per frame: two profiles at once show the stronger one (it has one history buffer)
	EdgeEcho best;
	for (const Running& r : m_running)
		if (const ScreenProfile* p = m_tune != nullptr ? m_tune->FindScreenProfile(r.profile) : nullptr)
			if (p->echo.strength * r.strength > best.strength)
			{
				best = p->echo;
				best.strength = p->echo.strength * r.strength;
			}
	return best;
}

void ScreenFx::DrawHud(ImDrawList* dl, float width, float height) const
{
	if (m_tune == nullptr) return;
	for (const Running& r : m_running)
		if (const ScreenProfile* p = m_tune->FindScreenProfile(r.profile); p != nullptr && r.strength > 0.0f)
			DrawEdgeBands(dl, width, height, p->bandColor, p->bandStrength * r.strength, p->bandWidth);
	if (m_hurtAge >= 0)
	{
		// sharp peak, then ease out: the hit is the instant, the fade is the after-image
		const float k = 1.0f - (float)m_hurtAge / (float)(std::max)(1, m_tune->hurtFlashFrames);
		DrawEdgeBands(dl, width, height, m_tune->hurtFlashColor, m_tune->hurtFlashStrength * k * k, m_tune->hurtFlashWidth);
	}
}

void ScreenFx::DrawEdgeBands(ImDrawList* dl, float W, float H, DirectX::XMFLOAT3 color, float alpha, float bandShare)
{
	// four edge bands, opaque at the edge -> clear inward (corners get both: a rounded-looking falloff)
	const float bw = W * bandShare, bh = H * bandShare;
	const int a = (int)(255.0f * std::clamp(alpha, 0.0f, 1.0f));
	const ImU32 dark = IM_COL32((int)(color.x * 255), (int)(color.y * 255), (int)(color.z * 255), a);
	const ImU32 clear = IM_COL32((int)(color.x * 255), (int)(color.y * 255), (int)(color.z * 255), 0);
	dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(bw, H), dark, clear, clear, dark);          // left
	dl->AddRectFilledMultiColor(ImVec2(W - bw, 0), ImVec2(W, H), clear, dark, dark, clear);      // right
	dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(W, bh), dark, dark, clear, clear);          // top
	dl->AddRectFilledMultiColor(ImVec2(0, H - bh), ImVec2(W, H), clear, clear, dark, dark);      // bottom
}

void ScreenFx::DrawDebugUI() const
{
	if (m_running.empty()) ImGui::TextDisabled("no screen profile playing");
	for (const Running& r : m_running) ImGui::Text("%s: %.2f (%d window%s on)", r.profile.c_str(), r.strength, (int)r.told.size(), r.told.size() == 1 ? "" : "s");
	ImGui::Text("hurt flash: %s", m_hurtAge >= 0 ? "on" : "off");
}
