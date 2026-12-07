#pragma once
#include "../../Engine/Core/MaterialFile.h"
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/MeshRenderer.h"
#include "../../Engine/Core/StaticCollisionMesh.h"

class Arena : public GameObject
{
public:
	void Init(ID3D11Device* device) override;
	void DrawTuningUI();
	MeshRenderer* GetLookMesh() { return m_mesh; }
	bool SaveMaterials() { return m_materials != nullptr && SaveMaterialSet(*m_materials); }
	bool MaterialFileLoaded() const { return m_materials != nullptr && m_materials->loaded; }
	const StaticCollisionMesh& GetCollision() const { return m_collision; }
private:
	MeshRenderer* m_mesh = nullptr;
	const std::string m_materialPath = "Game/Assets/Materials/arena.mat.json";
	MaterialSet* m_materials = nullptr;

	float m_scale = 0.01f;
	float m_height = 0.0f;
	float m_yaw = 0.0f;

	void HideParts();
	const std::string m_partsPath = "Game/Assets/Tuning/arena.json";

	void BuildCollision();
	StaticCollisionMesh m_collision;
	float m_collisionRadius = 45.0f;
	float m_collisionHeight = 15.0f;
	float m_collisionCell = 2.0f;
};