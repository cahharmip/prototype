#pragma once
#include "../../Engine/Core/MaterialFile.h"
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/MeshRenderer.h"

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
private:
	MeshRenderer* m_mesh = nullptr;
	const std::string m_materialPath = "Game/Assets/Materials/arena.mat.json"; // R09
	MaterialSet* m_materials = nullptr; // R09b: the shared set (ResourceManager), same objects in every scene

	// The FBX is in file cm: about 17000 x 6700 x 17800 (probe 10/30), so 0.01 = the real 170 m colosseum.
	float m_scale = 0.01f;   // TUNE: smaller = the walls come closer
	float m_height = 0.0f;   // TUNE: move it so the sand meets the floor (y = 0), no z-fighting with the blob shadow
	float m_yaw = 0.0f;
};