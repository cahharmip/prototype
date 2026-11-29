#pragma once
#include <functional>
#include "ITimelineTrack.h"

template <class T>
class StateTimelineTrack : public ITimelineTrack
{
public:
	using ApplyFunc = std::function<void(const T&)>;

	StateTimelineTrack() = delete;
	StateTimelineTrack(int newStartFrame, int newEndFrame, T activeValue, T defaultValue, ApplyFunc apply)
		: m_activeValue(activeValue), m_defaultValue(defaultValue), m_apply(apply)
	{
		startFrame = newStartFrame;
		endFrame = newEndFrame;
	}
	~StateTimelineTrack() override = default;
	void LeaveAt(float frame) override;
	void Update(int frame) override;
	void Reset() override;
private:
	T m_activeValue;
	T m_defaultValue;
	ApplyFunc m_apply;
	bool m_inside = false; // was inside the window last update: the default is written once, on the way out
};

// Outside the window: write the default ONCE, on the tick it leaves the window, and then leave the target alone.
// Before, it wrote the default on every update outside its window, so two tracks driving the same target (two
// speed sections, two windows of one hitbox) fought and the track added last always won. The leave runs in the
// timeline's first pass (Timeline::Update), before any window writes its value, so a window that starts on the
// frame this one ends keeps its value whichever track was added first.
// Two windows on the same target must not OVERLAP (then the last one written still wins).
template<class T>
inline void StateTimelineTrack<T>::LeaveAt(float frame)
{
	const int f = (int)frame;
	if (m_inside && !(f >= startFrame && f < endFrame))
	{
		if (m_apply != nullptr) m_apply(m_defaultValue);
		m_inside = false;
	}
}

// Inside the window: write the active value (every update).
template<class T>
inline void StateTimelineTrack<T>::Update(int frame)
{
	if (frame >= startFrame && frame < endFrame)
	{
		if (m_apply != nullptr) m_apply(m_activeValue);
		m_inside = true;
	}
}

// The timeline restarted or changed (Timeline::Reset / OnChangeTimeline): back to the default, so a window cut
// off in the middle (an attack cancelled, a hit reaction) doesn't leave its value behind.
template<class T>
inline void StateTimelineTrack<T>::Reset()
{
	if (m_apply != nullptr) m_apply(m_defaultValue);
	m_inside = false;
}
