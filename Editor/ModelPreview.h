#pragma once
#include "../Engine/Core/GameObject.h"
#include "../Engine/Core/HitboxDebugRenderer.h"
#include <memory>
#include <string>
#include <vector>

class Renderer;
class MeshRenderer;
class Skeleton;
class Animator;
class CameraComponent;

class ModelPreview
{
public:
	struct ColliderShape
	{
		std::string bone, joint;
		std::string bone2;
		bool onLimb = false;
		bool capsule = true;
		float radius = 0.1f, halfHeight = 0.0f;
		float reach = 0.0f, back = 0.0f;
		DirectX::XMFLOAT3 offset{};
		bool attack = false;
		bool enabled = true;
		bool selected = false;
	};

	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer);

	void SetModel(const std::string& modelFile, const std::string& materialFile, float scale);
	void SetClip(const std::string& clipFile);
	void SetColliders(std::vector<ColliderShape> colliders) { m_colliders = std::move(colliders); }
	struct TimelineClip
	{
		std::string file;
		int start = 0, clipIn = 0, clipOut = 0;
	};
	void ShowTimeline(const std::vector<TimelineClip>& clips, float frame);
	void SetReachMarker(float reach) { m_reach = reach; }

	void Tick(float seconds);
	void Draw(float x, float y, float width, float height, bool mouseOver);

	const std::string& GetStatus() const { return m_status; }
	const std::string& GetClipName() const { return m_clipFile; }
	static std::vector<std::string> Bones(const std::string& modelFile);

private:
	struct Body : GameObject
	{
		MeshRenderer* mesh = nullptr;
		Skeleton* skeleton = nullptr;
		Animator* animator = nullptr;
	};
	void Rebuild();
	void Frame();
	void DrawGrid();
	void DrawColliders();
	void DrawReach();

	ID3D11Device* m_device = nullptr;
	ID3D11DeviceContext* m_context = nullptr;
	Renderer* m_renderer = nullptr;
	std::unique_ptr<Body> m_body;
	std::unique_ptr<GameObject> m_floor;
	std::unique_ptr<GameObject> m_cameraObject;
	CameraComponent* m_camera = nullptr;
	HitboxDebugRenderer m_lines;

	std::string m_modelFile, m_materialFile, m_clipFile, m_clipKey;
	float m_scale = 1.0f;
	std::string m_status;
	std::vector<ColliderShape> m_colliders;
	bool m_needFrame = false;
	float m_reach = 0.0f;

	float m_yaw = 35.0f, m_pitch = 12.0f, m_distance = 3.0f;
	DirectX::XMFLOAT3 m_target{ 0.0f, 0.9f, 0.0f };
};
