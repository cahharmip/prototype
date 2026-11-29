#pragma once
#include "../../../Engine/Core/GameObject.h"
#include "../../../Engine/Core/MaterialFile.h"
#include "../../../Engine/Component/HitData.h"
#include "../../GameObject/IAttacker.h"
#include "../../GameObject/IHitReceiver.h"
#include <memory>
#include <unordered_map>
#include <string>
#include <vector>

class ActorRuntime;
class Animator;
class BaseCollider;
class BodyMotor;
class Collider;
class MeshRenderer;
class Skeleton;
class TimelinePlaylist;

// An actor's body (S2b): the GameObject that carries what the actor file's "body" section declares: the model and
// its materials, the clips, the colliders (D-55), and the timeline it stands in when nothing else plays. It has NO
// states: the actor's behavior and its Tasks (D-10) play timelines on it and move it.
// It is what the fight's systems talk to:
//   Event resolver   its Collider classifies a hit that reaches it, by the actor file's "hitRules" (pure: no HP)
//   Status resolver  Attributes / Effects / Events = the actor's (the resolver is the only attribute writer, Q-06)
//   Director         AttackTag / StrikeSide / StrikePoint (cue columns), HitMotion (pushback), the playlist (hit stop)
// The body section (Q-13: a broken one is refused with every problem listed):
//   "body": { "model": path, "materials": path, "vertexShader": path, "scale": 0.01, "yaw": 180,
//             "clips": [ { "id": "idle", "file": path } ... ],            loaded in this order, bound to the model
//             "standClip": "idle",                                       looped when it spawns (and on the title)
//             "lockOnAction": "lockOn", "moveAction": "move",            input actions the body itself reads
//             "colliders": [ ... ] }                                      in this order (the hit checks walk it)
//   a collider: { "id", "shape": "capsule" | "sphere", "role": "attack" | "hurt", "enabled": bool, "radius",
//                 "limb": { "from": bone, "joint": bone, "reach", "back" }    a capsule along a limb, past the joint
//              or "bone": name, "halfHeight" (capsule), "offset": [x, y, z]   on a bone
//                 "strikeSide": -1 | 1 (the camera kick follows the striking arm), "strikePoint": true (the counter
//                 knee's wind pressure starts here) }
class ActorBody : public GameObject, public IHitReceiver, public IAttacker
{
public:
	ActorBody();
	~ActorBody() override;

	// reads the "body" section of an actor file; false = refused, every problem in `problems` (call before Init)
	bool Load(const std::string& actorFile, std::vector<std::string>& problems);
	// the same check Load runs on the "body" section, plus "do its files exist", without loading anything: the
	// editor's verdict on a body is this, so the editor and the game can never disagree on what a body is
	static bool CheckBodyText(const std::string& actorText, std::vector<std::string>& problems);
	void Init(ID3D11Device* device) override;
	// the actor that owns this body (its brain: input, behavior, attributes). Null = a body on display (the title)
	void AttachActor(ActorRuntime* actor);
	ActorRuntime* Actor() const { return m_actor; }
	float DefaultScale() const { return m_def.scale; }

	BodyMotor* Motor() const { return m_motor; }
	Animator* GetAnimator() const { return m_animator; }
	TimelinePlaylist* Playlist() const { return m_playlist; }
	BaseCollider* FindCollider(const std::string& id) const; // by the collider's id in the body section; null = none
	bool HasClip(const std::string& id) const; // one of the body section's clips (loaded and bound to its model)

	// an attack starts (a strike, a counter): a new attack id (each victim takes one hit per id), the tag the status
	// resolver and the Director's cue table key on, whether the enemy's counter box may take it, and the side the
	// blow comes from (the victim's reaction follows it)
	void BeginAttack(const std::string& tag, bool isCounter, SwingSide swing);
	void EndCounter() { m_isCounter = false; }

	// IAttacker
	uint32_t GetAttackId() const override { return m_attackId; }
	bool IsAttackCollider(const BaseCollider* collider) const override;
	bool IsCounterAttack() const override { return m_isCounter; }
	std::string AttackTag() const override { return m_attackTag; }
	GameObject* CurrentTarget() const override;
	float StrikeSide() const override;
	SwingSide CurrentSwing() const override { return m_swing; }
	bool StrikePoint(DirectX::XMFLOAT3& out) const override;

	// IHitReceiver
	AttributeSet* Attributes() override;
	const EffectSet* Effects() const override;
	EventBoard* Events() override;
	const char* StateName() const override; // the behavior's current state id, "-" with none
	const char* ActorId() const override;   // its actor file's id, "" with no actor
	DirectX::XMFLOAT3 BodyCenter() const override;

	MeshRenderer* GetLookMesh() const { return m_mesh; }
	bool SaveMaterials() { return m_materials != nullptr && SaveMaterialSet(*m_materials); }
	bool MaterialFileLoaded() const { return m_materials != nullptr && m_materials->loaded; }

	// the attribute the body asks "alive?" (status.json's hp id)
	static constexpr const char* kHpAttribute = "hp";

private:
	struct ColliderDef
	{
		std::string id;
		bool sphere = false;
		bool attack = false;
		bool enabled = true;
		float radius = 0.1f;
		bool onLimb = false;
		std::string from, joint; // limb
		float reach = 0.0f, back = 0.0f;
		std::string bone;        // on a bone
		float halfHeight = 0.0f;
		DirectX::XMFLOAT3 offset{};
		float strikeSide = 0.0f;
		bool strikePoint = false;
	};
	struct ClipDef { std::string id, file; };
	struct BodyDef
	{
		std::string model, materials, vertexShader;
		float scale = 1.0f;
		float yaw = 0.0f;
		std::vector<ClipDef> clips;
		std::string standClip;
		std::string lockOnAction, moveAction;
		std::vector<ColliderDef> colliders;
	};

	// the one parser of the body section (Load and CheckBodyText): every problem listed, nothing loaded
	static bool ParseBody(const std::string& actorText, BodyDef& def, std::vector<std::string>& problems);
	void SetupColliders();
	void PlaceOnLimb(BaseCollider* box, const ColliderDef& def);
	HitResult ClassifyHit(const std::vector<HitInfo>& hits);
	void BeforeBehavior(ActorRuntime& actor); // the body's own step each tick (lock-on, the move direction)
	bool IsDead() const;

	BodyDef m_def;
	bool m_loaded = false;
	ActorRuntime* m_actor = nullptr;
	int m_moveAction = -1;
	int m_lockOnAction = -1;

	MeshRenderer* m_mesh = nullptr;
	Skeleton* m_skeleton = nullptr;
	Animator* m_animator = nullptr;
	TimelinePlaylist* m_playlist = nullptr;
	Collider* m_collider = nullptr;
	BodyMotor* m_motor = nullptr;
	MaterialSet* m_materials = nullptr; // the shared set (ResourceManager), same objects in every scene
	std::vector<BaseCollider*> m_colliders; // m_def.colliders order

	uint32_t m_attackId = 0;
	std::string m_attackTag = "unknown";
	bool m_isCounter = false;
	SwingSide m_swing = SwingSide::Straight;
	std::unordered_map<const GameObject*, uint32_t> m_lastHitAttackId; // one hit per attacker per attack
};
