#pragma once
#include "../../Engine/Component/Component.h"
#include "../../Engine/Core/StaticCollisionMesh.h"
#include "StageCollisionTuning.h"
#include <DirectXMath.h>

class GameObject;

// How a fighter's body meets the arena. A body is an upright cylinder; its radius is also its pushbox circle and the
// camera's fade size, so the three can never disagree. Its size is the actor's bodyRadius / bodyHeight stats; the
// numbers here only stand in when an actor has none (logged).
struct StageBody
{
	float radius = 0.7f; // m
	float height = 1.8f; // m above the feet: higher geometry (an arch) doesn't block it
};

// The ONE way a fighter's feet move on the ground: every Task step, the enemy's steps, the Director's pushback /
// knockback and the body push go through Move. With a stage, the step is swept against the arena and slides
// along what it hits (StaticCollisionMesh::MoveCylinder), so no step is long enough to pass through a wall.
// Without one (the title's fighter, the editor's preview, stage collision off) the position is just set.
class StageMover : public Component
{
public:
	void SetStage(const StaticCollisionMesh* stage, const StageCollisionTuning* tuning, const StageBody* body)
	{
		m_stage = stage;
		m_tuning = tuning;
		m_body = body;
	}
	// moves `who` toward `wanted` through its StageMover (or straight there if it has none). true = the stage
	// stopped, turned or pushed it, so it is not at `wanted`
	static bool Move(GameObject* who, const DirectX::XMFLOAT3& wanted);

private:
	bool MoveTo(const DirectX::XMFLOAT3& wanted);
	const StaticCollisionMesh* m_stage = nullptr;
	const StageCollisionTuning* m_tuning = nullptr; // the live tuning: the panel's sliders apply on the next step
	const StageBody* m_body = nullptr;
};
