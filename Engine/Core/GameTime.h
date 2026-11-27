#pragma once
#include <vector>

// Game time (D-10: one GameTime curve with a per-actor channel table).
//   the curve    ONE scale, the one the Director asks for (slow-mo, release ramps). The world runs on it.
//   channels     the table of owners (an actor's body) that are taken OFF the curve for now and run at 1x, so a
//                request can say "world slow, the player normal" (Fury). An owner not in the table follows the curve.
// GetTimeScale() is the scale of whoever is being updated now: a Scope names that owner around its update (the
// scene's object loop), so a timeline deep inside it reads its own channel without being told. Outside any Scope
// it is the curve. With the table empty every reader gets the curve, exactly as before the table existed.
class GameTime
{
public:
	static float GetTimeScale() { return ScaleOf(s_current); }
	static float CurveScale() { return s_curve; }
	static float ScaleOf(const void* owner)
	{
		for (const void* o : s_offCurve) if (o == owner && owner != nullptr) return 1.0f;
		return s_curve;
	}
	// the curve for everyone (the table is cleared: nobody is exempt)
	static void SetTimeScale(float scale) { s_curve = scale; s_offCurve.clear(); }
	// the curve for everyone but these owners, who run at 1x while it lasts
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
