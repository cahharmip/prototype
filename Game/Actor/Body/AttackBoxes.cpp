#include "AttackBoxes.h"
#include "../../../Engine/Component/BaseCollider.h"

void AttackBoxes::Set(std::vector<BaseCollider*> boxes)
{
	m_boxes = std::move(boxes);
	m_wasOpen.assign(m_boxes.size(), false);
}

void AttackBoxes::AfterTimeline(const std::function<void(BaseCollider& box)>& opened)
{
	for (size_t i = 0; i < m_boxes.size(); ++i)
	{
		BaseCollider* box = m_boxes[i];
		const bool open = box->IsEnabled();
		if (open && !m_wasOpen[i])
		{
			NewAttack();
			box->Update(0.0f);
			opened(*box);
		}
		m_wasOpen[i] = open;
	}
}
