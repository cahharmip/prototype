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

// The Actor tab's 3D viewport: the engine's own Renderer draws the selected model, playing the selected clip, into
// a rectangle of the window (a D3D viewport rect; the ImGui panel above it is see-through). Same pipeline, same
// materials, same skinning as the game, so what the designer sees is what the game draws.
class ModelPreview
{
public:
	struct ColliderShape
	{
		// the game's two placements (ActorBody): on a bone (bone, halfHeight, offset) or along a limb, past the joint
		// (bone = the limb's from, joint, reach, back), drawn by the same rule so the designer sees the game's shape
		std::string bone, joint;
		std::string bone2;                      // not empty: a sphere halfway between bone and bone2 (the enemy's slam)
		bool onLimb = false;
		bool capsule = true;
		float radius = 0.1f, halfHeight = 0.0f; // metres
		float reach = 0.0f, back = 0.0f;        // metres past the joint
		DirectX::XMFLOAT3 offset{};             // the bone's own units
		bool attack = false;                    // hits others (else: gets hit)
		bool enabled = true;                    // on from the start (off ones are drawn faint)
		bool selected = false;
	};

	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer);

	// what to show; a change rebuilds the body / restarts the clip. Missing files show nothing + a reason.
	void SetModel(const std::string& modelFile, const std::string& materialFile, float scale);
	void SetClip(const std::string& clipFile); // "" = the bind pose
	void SetColliders(std::vector<ColliderShape> colliders) { m_colliders = std::move(colliders); }
	// a timeline's clips instead of one looping clip (the Timeline tab): the engine's own AnimationTimelineTrack poses
	// the body at `frame`, so the preview is the pose the game plays on that timeline frame
	struct TimelineClip
	{
		std::string file; // the .anim
		int start = 0, clipIn = 0, clipOut = 0;
	};
	void ShowTimeline(const std::vector<TimelineClip>& clips, float frame);
	// a tracking window's reach: a ring on the floor round the body and a stand-in target where the body faces (+Z);
	// metres, <= 0 = none
	void SetReachMarker(float reach) { m_reach = reach; }

	void Tick(float seconds);  // the clip's time, on the editor's fixed 60 Hz tick
	// orbit (right / left drag), zoom (wheel) while the mouse is over the rect; then draws into it (pixels)
	void Draw(float x, float y, float width, float height, bool mouseOver);

	const std::string& Status() const { return m_status; } // why nothing shows ("" = fine)
	const std::string& ClipName() const { return m_clipFile; }
	// the bone names of a .model (sorted): the collider bone list and its check
	static std::vector<std::string> Bones(const std::string& modelFile);

private:
	struct Body : GameObject
	{
		MeshRenderer* mesh = nullptr;
		Skeleton* skeleton = nullptr;
		Animator* animator = nullptr;
	};
	void Rebuild();
	void Frame(); // camera distance / target from the shown pose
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

	// orbit camera (degrees / metres)
	float m_yaw = 35.0f, m_pitch = 12.0f, m_distance = 3.0f;
	DirectX::XMFLOAT3 m_target{ 0.0f, 0.9f, 0.0f };
};
