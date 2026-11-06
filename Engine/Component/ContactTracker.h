#pragma once
#include <vector>
#include <functional>
#include <algorithm>

template <class T>
class ContactTracker
{
public:
	using OnHit = std::function<void(T*)>;
	using OnStay = std::function<void(T*)>;
	using OnExit = std::function<void(T*)>;

	void OnCollide(T* hitCollider);
	void UpdateCollideInfo();

	void AddOnHit(OnHit newOnHit) { onHit.push_back(newOnHit); };
	void AddOnStay(OnStay newOnStay) { onStay.push_back(newOnStay); };
	void AddOnExit(OnExit newOnExit) { onExit.push_back(newOnExit); };
private:
	std::vector<OnHit> onHit{};
	std::vector<OnStay> onStay{};
	std::vector<OnExit> onExit{};
	std::vector<T*> m_hit_collider{};
	std::vector<T*> m_prev_hit_collider{};
};

template<class T>
inline void ContactTracker<T>::OnCollide(T* hitCollider)
{
	m_hit_collider.push_back(hitCollider);
}

template<class T>
inline void ContactTracker<T>::UpdateCollideInfo()
{
	if (m_prev_hit_collider.size() == 0 && m_hit_collider.size() == 0) return;

	for (auto hitCollider : m_hit_collider)
	{
		if (std::find(m_prev_hit_collider.begin(), m_prev_hit_collider.end(), hitCollider) != m_prev_hit_collider.end())
		{
			for (auto& onStayFunc : onStay)
			{
				onStayFunc(hitCollider);
			}
		}
		else
		{
			for (auto& onHitFunc : onHit)
			{
				onHitFunc(hitCollider);
			}
		}
	}

	for (auto prevHitCollider : m_prev_hit_collider)
	{
		if (std::find(m_hit_collider.begin(), m_hit_collider.end(), prevHitCollider) == m_hit_collider.end())
		{
			for (auto& onExitFunc : onExit)
			{
				onExitFunc(prevHitCollider);
			}
		}
	}

	m_prev_hit_collider = m_hit_collider;
	m_hit_collider.clear();
}
