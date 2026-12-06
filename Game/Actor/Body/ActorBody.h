#pragma once
#include "../../../Engine/Core/GameObject.h"
#include "../../../Engine/Core/MaterialFile.h"
#include "../../../Engine/Component/HitData.h"
#include "../../GameObject/IAttacker.h"
#include "../../GameObject/IHitReceiver.h"
#include "../../Timeline/TimelineFile.h"
#include "../Runtime/Motion.h"
#include <memory>
#include <optional>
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
class VfxLibrary;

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
//             "lockOnAction": "lockOn", "moveAction": "move",            input actions the body itself reads (optional:
//                                                                        a body with none never turns or locks on by pad)
//             "colliders": [ ... ] }                                      in this order (the hit checks walk it)
//   a collider: { "id", "shape": "capsule" | "sphere", "role": "attack" | "hurt" | "counter", "enabled": bool, "radius",
//                 "limb": { "from": bone, "joint": bone, "reach", "back" }    a capsule along a limb, past the joint
//                                                                             (a sphere: centred `reach` past the joint)
//              or "bone": name, "halfHeight" (capsule), "axis": [x, y, z], "offset": [x, y, z]   on a bone
//              or "between": [bone, bone]                                    a sphere halfway between both bones' origins
//                 "strikeSide": -1 | 1 (the camera kick follows the striking arm), "strikePoint": true (the counter
//                 knee's wind pressure starts here) }
//   radius / halfHeight / reach / back are metres. On a bone, "axis" (the capsule's direction, default [0, 1, 0]) and
//   "offset" (from the bone's origin) are in the bone's own frame and the model file's units, so the body's scale
//   applies to the offset (0.02 makes 10 file units 0.2 m). A "between" sphere has no bone frame: no offset.
//   role "counter": gets hit like "hurt", but only by a counter move (an attack begun with isCounter); every other
//   attack passes through it. It is not the body's centre (that is the first "hurt" collider).
class ActorBody : public GameObject, public IHitReceiver, public IAttacker, public MotionOwner
{
public:
	ActorBody();
	~ActorBody() override;

	enum class ColliderRole { Hurt, Attack, Counter };
	struct ColliderDef
	{
		std::string id;
		bool sphere = false;
		ColliderRole role = ColliderRole::Hurt;
		bool enabled = true;
		float radius = 0.1f;
		bool onLimb = false;
		std::string from, joint; // limb
		float reach = 0.0f, back = 0.0f;
		std::string bone;        // on a bone
		float halfHeight = 0.0f;
		DirectX::XMFLOAT3 axis{ 0.0f, 1.0f, 0.0f };
		DirectX::XMFLOAT3 offset{};
		std::string betweenA, betweenB; // between two bones (both set)
		float strikeSide = 0.0f;
		bool strikePoint = false;
		bool Between() const { return !betweenA.empty(); }
	};
	struct ClipDef { std::string id, file; };
	struct BodyDef
	{
		std::string model, materials, vertexShader;
		float scale = 1.0f;
		float yaw = 0.0f;
		std::vector<ClipDef> clips;
		std::string standClip;
		std::string lockOnAction, moveAction; // "" = none
		std::vector<ColliderDef> colliders;
	};

	// The pieces of a body any GameObject with a body section uses (this class, and a C++ actor class that keeps its
	// own components, e.g. the enemy until its states are actor states), so a body section means one thing everywhere:
	// the one parser of the body section (Load and CheckBodyText): every problem listed, nothing loaded
	static bool ParseBody(const std::string& actorText, BodyDef& def, std::vector<std::string>& problems);
	static bool ParseBodyFile(const std::string& actorFile, BodyDef& def, std::vector<std::string>& problems);
	// its clips (bound to its model), the model and the material set (split into the set's slots); false = a file
	// failed, each one listed
	static bool LoadBodyFiles(const BodyDef& def, MeshRenderer& mesh, MaterialSet*& materials, std::vector<std::string>& problems);
	// its colliders on `collider`, in file order, each following its placement every frame; `defs` must outlive them
	// (a limb collider reads its def every frame). Returns them in the same order.
	static std::vector<BaseCollider*> BuildColliders(Collider& collider, Skeleton& skeleton, const std::vector<ColliderDef>& defs);
	// a capsule's or a sphere's radius (the two keep it apart)
	static void SetRadius(BaseCollider* box, float radius);
	// the role of `collider` among `boxes` (built from `defs`, same order); empty = not one of them
	static std::optional<ColliderRole> RoleOf(const std::vector<BaseCollider*>& boxes, const std::vector<ColliderDef>& defs, const BaseCollider* collider);
	// true = `attacker`'s blow passes through our `collider` (a "counter" collider takes only a counter move)
	static bool PassesThrough(const std::vector<BaseCollider*>& boxes, const std::vector<ColliderDef>& defs, const BaseCollider* collider,
		const IAttacker& attacker);
	// its "counter" boxes on or off for this tick. On: their size from the file (the F1 panel may have changed it), and
	// placed at this tick's bones now (the Collider part ran before the pose and skipped them while they were off)
	static void SetCounterBoxes(const std::vector<BaseCollider*>& boxes, const std::vector<ColliderDef>& defs, bool on);
	// a "hitRules" hitType word as the hit type ("" = no rule held: Normal)
	static HitType HitTypeOf(const std::string& hitType);

	// reads the "body" section of an actor file; false = refused, every problem in `problems` (call before Init)
	bool Load(const std::string& actorFile, std::vector<std::string>& problems);
	// the same check Load runs on the "body" section, plus "do its files exist", without loading anything: the
	// editor's verdict on a body is this, so the editor and the game can never disagree on what a body is
	static bool CheckBodyText(const std::string& actorText, std::vector<std::string>& problems);
	void Init(ID3D11Device* device) override;
	// the part of Init with no GPU work: its colliders, the skeleton on its model, its stand clip. Init runs it last;
	// a body that is only checked (does the fight refuse this file?) runs only this, so its Tasks bind against the
	// same colliders and clips the fight gives them. Call it OR Init, once.
	void Assemble();
	// the actor that owns this body (its brain: input, behavior, attributes). Null = a body on display (the title)
	void AttachActor(ActorRuntime* actor);
	ActorRuntime* Actor() const { return m_actor; }
	float DefaultScale() const { return m_def.scale; }

	BodyMotor* Motor() const { return m_motor; }
	Animator* GetAnimator() const { return m_animator; }
	TimelinePlaylist* Playlist() const { return m_playlist; }
	BaseCollider* FindCollider(const std::string& id) const; // by the collider's id in the body section; null = none
	bool HasClip(const std::string& id) const; // one of the body section's clips (loaded and bound to its model)
	// what a .timeline file played on this body may name: its attack colliders (by id, in the body section's order),
	// its animator, the registered motions it can run (on itself); a Task adds its state's params
	TimelineFile::Bindings FileBindings();
	// the effects a vfx bar plays (the scene's library, set after the body is built; none set = the bar plays nothing)
	void SetVfx(VfxLibrary* vfx) { m_vfx = vfx; }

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
	ActorStats* Stats() override;
	const EffectSet* Effects() const override;
	EventBoard* Events() override;
	const char* StateName() const override; // the behavior's current state id, "-" with none
	const char* ActorId() const override;   // its actor file's id, "" with no actor
	DirectX::XMFLOAT3 BodyCenter() const override;

	// MotionOwner: a timeline's motion moves this body toward its lock-on target. No Turner: its Tasks turn it
	// (BodyMotor), so only the motions that do not turn are offered to its files
	GameObject& MovedBody() override { return *this; }
	const GameObject* MotionTarget() const override;
	MotionMemory& Memory() override { return m_motionMemory; }

	MeshRenderer* GetLookMesh() const { return m_mesh; }
	bool SaveMaterials() { return m_materials != nullptr && SaveMaterialSet(*m_materials); }
	bool MaterialFileLoaded() const { return m_materials != nullptr && m_materials->loaded; }

	// the attribute the body asks "alive?" (status.json's hp id)
	static constexpr const char* kHpStat = "hp";

private:
	VfxLibrary* m_vfx = nullptr;
	void SetupColliders();
	static void PlaceOnLimb(Skeleton& skeleton, BaseCollider* box, const ColliderDef& def);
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
	MotionMemory m_motionMemory;
};
