#pragma once
#include "../../Engine/Core/MaterialFile.h"
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/MeshRenderer.h"
#include "../../Engine/Core/StaticCollisionMesh.h"

// The colosseum around the fight: a static model, so the player can feel the movement
// (the skybox alone gives nothing to measure speed against).
class Arena : public GameObject
{
public:
	void Init(ID3D11Device* device) override;
	void DrawTuningUI();
	MeshRenderer* GetLookMesh() { return m_mesh; } // R05/R07: Materials panel (one material per slot)
	bool SaveMaterials() { return m_materials != nullptr && SaveMaterialSet(*m_materials); } // R09: the panel's Save
	bool MaterialFileLoaded() const { return m_materials != nullptr && m_materials->loaded; } // R09c: false = defaults shown
	const StaticCollisionMesh& GetCollision() const { return m_collision; } // R11: what the camera arm can't pass
private:
	MeshRenderer* m_mesh = nullptr;
	const std::string m_materialPath = "Game/Assets/Materials/arena.mat.json"; // R09
	MaterialSet* m_materials = nullptr; // R09b: the shared set (ResourceManager), same objects in every scene

	// The FBX is in file cm: about 17000 x 6700 x 17800 (probe 10/30), so 0.01 = the real 170 m colosseum.
	float m_scale = 0.01f;   // TUNE: smaller = the walls come closer
	float m_height = 0.0f;   // TUNE: move it so the sand meets the floor (y = 0), no z-fighting with the blob shadow
	float m_yaw = 0.0f;

	// S17 (D-98): arena parts removed at load, drawn AND collision (the pillar is gone, not just invisible). The list
	// is data: the .model was cooked into one piece per material, so a part is a box of its triangles, not a name.
	void HideParts();
	const std::string m_partsPath = "Game/Assets/Tuning/arena.json";

	// R11: the camera's collision = the arena's own triangles near the fight (measured 11/17: the inner wall stands
	// 17-32 m from the centre, the seats rise behind it), not a hand-placed cylinder that would miss the gates
	void BuildCollision();
	StaticCollisionMesh m_collision;
	float m_collisionRadius = 45.0f; // m: the wall + the first seat rows
	float m_collisionHeight = 15.0f; // m: higher than any camera gets
	float m_collisionCell = 2.0f;    // m: grid cell (a camera arm crosses a few)
};