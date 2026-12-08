#pragma once
#include <cstdint>
#include <functional>
#include <vector>

class BaseCollider;

class AttackBoxes
{
public:
	void Set(std::vector<BaseCollider*> boxes);
	const std::vector<BaseCollider*>& GetBoxes() const { return m_boxes; }

	void NewAttack() { ++m_attackId; }
	uint32_t GetAttackId() const { return m_attackId; }

	void AfterTimeline(const std::function<void(BaseCollider& box)>& opened);

private:
	std::vector<BaseCollider*> m_boxes;
	std::vector<bool> m_wasOpen;
	uint32_t m_attackId = 0;
};
