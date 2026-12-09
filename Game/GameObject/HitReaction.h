#pragma once
#include "IAttacker.h"
#include <DirectXMath.h>

namespace HitReaction
{
	enum class Type { Flinch, Hurt, Countered, Count };
	enum class From { Front, Back, Left, Right, Count };
	const char* KindName(Type kind);
	const char* FromName(From from);

	struct DegreeTable
	{
		float values[(int)From::Count][(int)Type::Count] = {};
	};

	struct Lean
	{
		DirectX::XMFLOAT3 push{};
		From from = From::Front;
		float towardRight = 0.0f;
		float towardBack = 0.0f;
		float weight[(int)From::Count] = {};
		float Blend(const DegreeTable& table, Type kind) const
		{
			float blended = 0.0f;
			for (int from = 0; from < (int)From::Count; ++from) blended += weight[from] * table.values[from][(int)kind];
			return blended;
		}
	};
	DirectX::XMFLOAT3 Push(DirectX::XMFLOAT3 attackerPos, DirectX::XMFLOAT3 victimPos, SwingSide side, float swingDegrees);
	Lean Read(DirectX::XMFLOAT3 push, float victimYawDegrees);
}
