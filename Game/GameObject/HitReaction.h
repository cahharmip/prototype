#pragma once
#include "IAttacker.h"
#include <DirectXMath.h>
#include <string>

// Directional hit reactions: which way a blow carries a body, and how far its spine leans away from it.
//   * the push: from the attacker to the victim (flat), turned toward where a side blow travels: a blow from the
//     attacker's left (a left hook) carries the victim toward the attacker's right, by sideSwingDegrees
//   * where it comes from, the victim's own view: front / back / left / right. Each has its own lean per reaction
//     (flinch, hurt, countered); a blow between two of them blends their leans (cos^2 / sin^2, so the sum stays 1)
//   * the lean itself is the push direction, not a fixed bone axis: the spine tips the way the blow carries it,
//     whatever the clip's pose is
// The numbers are data: Game/Assets/Tuning/enemy_reactions.json, read strictly (a broken file is refused with every
// problem in one message, and then nothing leans and every push goes straight away from the attacker).
namespace HitReaction
{
	constexpr const char* kPath = "Game/Assets/Tuning/enemy_reactions.json";

	enum class Kind { Flinch, Hurt, Countered, Count };
	enum class From { Front, Back, Left, Right, Count };
	const char* KindName(Kind kind);
	const char* FromName(From from);

	struct Tuning
	{
		float sideSwingDegrees = 0.0f; // how far a side blow turns the push off the attacker -> victim line
		float leanDegrees[(int)From::Count][(int)Kind::Count] = {}; // spine lean away from the hit at the impact
		// the head whips away from the blow: a side blow turns the face away, a straight one snaps the chin back
		float headSnapDegrees[(int)From::Count][(int)Kind::Count] = {};
		// the chest turns about the vertical with a side blow (the shoulders rotate away); a straight one barely turns it
		float twistDegrees[(int)From::Count][(int)Kind::Count] = {};
		float flinchSeconds = 0.25f;   // how long a flinch (a hit that doesn't stagger) takes to settle back, game seconds
		// the stagger's (Hurt) bend: rises to full over riseFrames, settled by bendFrames; then the hurt clip plays clean
		int hurtBendFrames = 18;
		int hurtBendRiseFrames = 3;
		int counteredBendFrames = 120; // the countered bend (its clip runs 120 frames; the bend can end sooner)
	};
	// false = refused (logged with every problem); `out` then leans nothing and swings nothing
	bool Load(const std::string& path, Tuning& out);

	// one blow, as the victim reads it at the moment it lands
	struct Lean
	{
		DirectX::XMFLOAT3 push{};   // flat world direction the blow carries the victim; zero = no blow yet
		From from = From::Front;    // the strongest of the four
		float towardRight = 0.0f;   // the push in the victim's own frame: + = toward its right
		float towardBack = 0.0f;    //                                    + = toward its back
		float degrees[(int)Kind::Count] = {};
		float headDegrees[(int)Kind::Count] = {};
		float twistDegrees[(int)Kind::Count] = {};
	};
	// the flat push of a blow from attackerPos onto victimPos (no distance: straight along +z)
	DirectX::XMFLOAT3 Push(DirectX::XMFLOAT3 attackerPos, DirectX::XMFLOAT3 victimPos, SwingSide side, float swingDegrees);
	// that push read by a victim facing victimYawDegrees (forward = (sin, 0, cos), the way the actors turn)
	Lean Read(DirectX::XMFLOAT3 push, float victimYawDegrees, const Tuning& tuning);
}
