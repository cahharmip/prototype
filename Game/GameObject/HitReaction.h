#pragma once
#include "IAttacker.h"
#include <DirectXMath.h>

// Directional hit reactions: which way a blow carries a body, and how its own view splits that push.
//   * the push: from the attacker to the victim (flat), turned toward where a side blow travels: a blow from the
//     attacker's left (a left hook) carries the victim toward the attacker's right, by the body's sideSwingDegrees
//   * where it comes from, the victim's own view: front / back / left / right weights (cos^2 / sin^2, so the sum
//     stays 1); a reaction blends its per-direction numbers with them (DegreeTable)
// The numbers belong to the body: its actor file's "reactions" section (BodyReactions, BoneBend).
namespace HitReaction
{
	enum class Kind { Flinch, Hurt, Countered, Count };
	enum class From { Front, Back, Left, Right, Count };
	const char* KindName(Kind kind);
	const char* FromName(From from);

	// a number per direction the blow comes from and per reaction kind (degrees of a lean, a turn ...)
	struct DegreeTable
	{
		float values[(int)From::Count][(int)Kind::Count] = {};
	};

	// one blow, as the victim reads it at the moment it lands
	struct Lean
	{
		DirectX::XMFLOAT3 push{};   // flat world direction the blow carries the victim
		From from = From::Front;    // the strongest of the four
		float towardRight = 0.0f;   // the push in the victim's own frame: + = toward its right
		float towardBack = 0.0f;    //                                    + = toward its back
		float weight[(int)From::Count] = {};
		// a table blended by this blow's direction weights, for one reaction kind
		float Blend(const DegreeTable& table, Kind kind) const
		{
			float blended = 0.0f;
			for (int from = 0; from < (int)From::Count; ++from) blended += weight[from] * table.values[from][(int)kind];
			return blended;
		}
	};
	// the flat push of a blow from attackerPos onto victimPos (no distance: straight along +z)
	DirectX::XMFLOAT3 Push(DirectX::XMFLOAT3 attackerPos, DirectX::XMFLOAT3 victimPos, SwingSide side, float swingDegrees);
	// that push read by a victim facing victimYawDegrees (forward = (sin, 0, cos), the way the actors turn)
	Lean Read(DirectX::XMFLOAT3 push, float victimYawDegrees);
}
