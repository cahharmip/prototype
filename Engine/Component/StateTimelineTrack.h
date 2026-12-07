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
	bool m_inside = false;
};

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

template<class T>
inline void StateTimelineTrack<T>::Update(int frame)
{
	if (frame >= startFrame && frame < endFrame)
	{
		if (m_apply != nullptr) m_apply(m_activeValue);
		m_inside = true;
	}
}

template<class T>
inline void StateTimelineTrack<T>::Reset()
{
	if (m_apply != nullptr) m_apply(m_defaultValue);
	m_inside = false;
}
