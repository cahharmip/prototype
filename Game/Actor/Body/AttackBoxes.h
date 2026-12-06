#pragma once
#include <cstdint>
#include <functional>
#include <vector>

class BaseCollider;

// A body's attack boxes as its timelines open and close them. Every opening is a new attack, with its own id, so the
// victim's "same attack" check lets every hit of a combo land. An opened box is placed at this tick's bones at once:
// the Collider part ran before the timeline opened it, and the hits are checked before its next update.
class AttackBoxes
{
public:
	void Set(std::vector<BaseCollider*> boxes);
	const std::vector<BaseCollider*>& Boxes() const { return m_boxes; }

	void NewAttack() { ++m_attackId; } // an attack starts (each box opening is one too)
	uint32_t AttackId() const { return m_attackId; }

	// after its timeline ran this tick: `opened` is told every box that opened now, once it is placed
	void AfterTimeline(const std::function<void(BaseCollider& box)>& opened);

private:
	std::vector<BaseCollider*> m_boxes;
	std::vector<bool> m_wasOpen; // m_boxes order: open after last tick's timeline
	uint32_t m_attackId = 0;
};
