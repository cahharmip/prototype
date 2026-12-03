#include "HudGauges.h"
#include "../../Engine/pch.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../../Engine/Core/GameObject.h"
#include "../Actor/Runtime/Attributes.h"
#include "../GameObject/IHitReceiver.h"
#include "../Scene/RageGauge.h"
#include <algorithm>
#include <cmath>

namespace
{
	ImU32 ToImColor(const DirectX::XMFLOAT4& color)
	{
		auto channel = [](float share) { return (int)std::lround(share * 255.0f); };
		return IM_COL32(channel(color.x), channel(color.y), channel(color.z), channel(color.w));
	}
}

bool HudGauges::Load(const std::string& path)
{
	m_views.clear();
	return m_layout.Load(path);
}

void HudGauges::Build(EventBus& bus, const FindActor& findActor)
{
	m_views.clear();
	for (const GaugeDecl& decl : m_layout.Gauges())
	{
		GameObject* actor = findActor(decl.actor);
		if (actor == nullptr) continue; // that actor is not in this fight
		IHitReceiver* receiver = dynamic_cast<IHitReceiver*>(actor);
		AttributeSet* attributes = receiver != nullptr ? receiver->Attributes() : nullptr;
		const int slot = attributes != nullptr ? attributes->Find(decl.stat) : -1;
		if (slot < 0)
		{
			Debug::Log(L"HUD: gauge \"" + Debug::ToWideString(decl.id.c_str()) + L"\": actor \"" + Debug::ToWideString(decl.actor.c_str()) +
				L"\" has no stat \"" + Debug::ToWideString(decl.stat.c_str()) + L"\", the gauge is not drawn\n");
			continue;
		}
		m_views.push_back(std::make_unique<GaugeView>(decl, actor, attributes->Value(slot), attributes->Max(slot), bus));
	}
}

const GaugeView* HudGauges::View(const std::string& gaugeId) const
{
	for (const std::unique_ptr<GaugeView>& view : m_views) if (view->Decl().id == gaugeId) return view.get();
	return nullptr;
}

void HudGauges::Draw(ImDrawList* drawList, float screenWidth, float screenHeight, const RageGauge& rageGauge, const IsInMode& isInMode) const
{
	if (drawList == nullptr || !m_layout.IsLoaded()) return;
	const float frame = m_layout.FrameSize();
	const ImU32 frameColor = ToImColor(m_layout.FrameColor());
	auto bar = [drawList, frame, frameColor](float left, float top, float width, float height, float ratio, unsigned int fill)
		{
			drawList->AddRectFilled(ImVec2(left - frame, top - frame), ImVec2(left + width + frame, top + height + frame), frameColor);
			drawList->AddRectFilled(ImVec2(left, top), ImVec2(left + width * std::clamp(ratio, 0.0f, 1.0f), top + height), fill);
		};
	for (const std::unique_ptr<GaugeView>& view : m_views)
	{
		const GaugeDecl& decl = view->Decl();
		if (decl.look == HudLayout::kLookBar)
		{
			bar(decl.left.At(screenWidth), decl.top.At(screenHeight), decl.width.At(screenWidth), decl.height, view->Ratio(), ToImColor(decl.color));
		}
		else if (decl.look == HudLayout::kLookRage && view->HasMax())
		{
			const GaugeDecl* above = m_layout.Find(decl.under);
			if (above == nullptr) continue;
			const float aboveBottom = above->top.At(screenHeight) + above->height + frame;
			rageGauge.Draw(drawList, bar, above->left.At(screenWidth), aboveBottom, above->width.At(screenWidth), view->Ratio(), isInMode(view->Actor()));
		}
	}
}
