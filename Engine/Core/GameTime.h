#pragma once
#include <vector>

class GameTime
{
public:
	static float GetTimeScale() { return ScaleOf(s_current); }
	static float CurveScale() { return s_curve; }
	static float ScaleOf(const void* owner)
	{
		for (const void* o : s_offCurve)
		{
			if (o == owner && owner != nullptr) return 1.0f;
		}
		return s_curve;
	}
	static void SetTimeScale(float scale) { s_curve = scale; s_offCurve.clear(); }
	static void SetTimeScale(float scale, const std::vector<const void*>& offCurve) { s_curve = scale; s_offCurve = offCurve; }

	class Scope
	{
	public:
		explicit Scope(const void* owner) : m_previous(s_current) { s_current = owner; }
		~Scope() { s_current = m_previous; }
		Scope(const Scope&) = delete;
		Scope& operator=(const Scope&) = delete;
	private:
		const void* m_previous;
	};

private:
	static inline float s_curve = 1.0f;
	static inline std::vector<const void*> s_offCurve;
	static inline const void* s_current = nullptr;
};
