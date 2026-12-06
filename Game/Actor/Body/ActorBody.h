#pragma once
#include "../../../Engine/Core/GameObject.h"
#include "../../../Engine/Core/MaterialFile.h"
#include "../../../Engine/Component/HitData.h"
#include "../../GameObject/IAttacker.h"
#include "../../GameObject/IHitReceiver.h"
#include "../../GameObject/HitReaction.h"
#include "../../GameObject/EnemyAIController.h"
#include "../../Timeline/TimelineFile.h"
#include "../../Timeline/EnemyAttackEvents.h"
#include "../Runtime/Motion.h"
#include "AttackBoxes.h"
#include "AttackSet.h"
#include "BodyPhases.h"
#include "BodyReactionSet.h"
#include "GroundSlam.h"
#include "HitHolds.h"
#include "NeckTwist.h"
#include "TargetMoves.h"
#include "VerdictReactions.h"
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
class EventBoard;
class MeshRenderer;
class ParticleSystem;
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
//             "centerBone": bone,                                        its centre (optional; else its first hurt collider)
//             "newAttackPerBoxOpening": true,                            every attack box its timeline opens is a new
//                                                                        attack (a combo in one file; optional)
//             "behaviorInBody": true,                                    its behavior ticks inside its update, between
//                                                                        its animator and its timelines, its colliders
//                                                                        before its pose (the old enemy order; optional)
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
// Its other parts are switched on by their own sections of the actor file (BindParts; the player's file has none):
//   "controller" (its AI presses its input actions), "timelines" (the timelines its states play; every other file in
//   its folder is an attack: AttackSet), "verdictReactions", "holds", "groundSlam", "phases", "neckTwist", "tracking",
//   "reactions" (its bone bend), "counterBoxWhen".
class ActorBody : public GameObject, public IHitReceiver, public IAttacker, public MotionOwner, public MotionTurner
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
		std::string centerBone;               // "" = its first hurt collider
		bool newAttackPerBoxOpening = false;
		bool behaviorInBody = false;
		std::vector<ColliderDef> colliders;
	};

	// The pieces of a body any GameObject with a body section uses, so a body section means one thing everywhere:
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
	// the attacks in an actor's timeline folder: every file but the ones its file's "timelines" says its states play
	static std::vector<std::string> AttackNamesOf(const std::string& actorId, const std::string& actorFile);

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
	// its parts from the actor file's own sections (see the class comment), checked against the body: call after
	// AttachActor, before Init / Assemble. False = refused, every problem in `problems`
	bool BindParts(std::vector<std::string>& problems);
	ActorRuntime* Actor() const { return m_actor; }
	float DefaultScale() const { return m_def.scale; }
	void Update(float deltaTime) override;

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
	uint32_t GetAttackId() const override { return m_attackBoxes.AttackId(); }
	bool IsAttackCollider(const BaseCollider* collider) const override;
	bool IsCounterAttack() const override { return m_isCounter; }
	// the tag of its attack: BeginAttack's, or with a controller "<actor id>.<its pending attack>" (the enemy's)
	std::string AttackTag() const override;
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
	int PhasesLeft() const override { return m_phases.PhasesLeft(); }
	// a counter verdict holds it on its attacking frame until the Director's counter sequence lets go
	void ReleaseCounterHold() override;
	void HoldForFury() override;
	void ReleaseFuryHold() override;

	// MotionOwner: a timeline's motion moves this body toward its target. A body with a "tracking" section also turns
	// itself in a motion (its own turn per tick, the wind-up twist, its neck); without one its Tasks turn it (BodyMotor)
	// and only the motions that do not turn are offered to its files
	GameObject& MovedBody() override { return *this; }
	const GameObject* MotionTarget() const override;
	MotionMemory& Memory() override { return m_motionMemory; }
	MotionTurner* Turner() override { return m_hasTracking ? this : nullptr; }

	MeshRenderer* GetLookMesh() const { return m_mesh; }
	bool SaveMaterials() { return m_materials != nullptr && SaveMaterialSet(*m_materials); }
	bool MaterialFileLoaded() const { return m_materials != nullptr && m_materials->loaded; }

	// the attribute the body asks "alive?" (status.json's hp id)
	static constexpr const char* kHpStat = "hp";
	bool IsDead() const;

	// ---- a body with its own target and AI (the enemy's: "controller", "timelines" ...) -------------------------
	// the target it chases; null = none (its states stay in Idle, nothing reads a target)
	void SetTarget(GameObject* target) { m_target = target; }
	void SetParticles(ParticleSystem* particles) { m_particles = particles; }
	// SlamLanded, each attack's beats (EnemyAttackEvents), EnemyRoar and EnemyAttackEnded "<timeline>" go here
	void SetDirectorInbox(EventBoard* inbox) { m_directorInbox = inbox; }
	// every (event id, name) it can post, for the Director's load check of a row's when.name
	const EnemyAttackEvents::Names& DirectorEventNames() const { return m_directorEventNames; }
	// the attacks whose timeline file was refused (the Director skips its rows naming them)
	const std::vector<std::string>& RefusedAttacks() const { return m_attackSet.Refused(); }
	bool HasController() const { return m_controller != nullptr; }
	EnemyAIController& Ai() { return *m_controller; } // BindParts refuses a Task that asks without a controller
	// what its current state says about its body: a bool param of the state (its own or its group's) is on
	bool StateParamOn(const char* paramId) const;
	bool IsStateTimeline(const std::string& name) const; // one of the timelines its file's "timelines" says its states play
	// what its states' Tasks do with it
	void PlayStateTimeline(const std::string& name, bool restart);
	void TrackTarget() { TurnTowardTarget(m_tracking.degreesPerFrame); }
	void RunTowardTarget(float deltaTime, float speed); // along its facing while it turns, so it curves into the turn
	void StartStrafe(float side, const std::string& timeline);
	void StrafeStep(float deltaTime, float speed); // round the target to its side, facing it; a negative speed = the other way
	void SetPendingAttack(const std::string& name) { m_pendingAttack = name; }
	void StartPendingAttack();
	void EndPendingAttack(); // however it ends: the Director hears it
	void AnnounceRoar() { PostToDirector("EnemyRoar", ""); }
	void ClearCounterRelease() { m_counterReleased = false; }
	void EnterPhaseBreak(const std::string& timeline);
	void HoldPhaseBreakPose(const std::string& timeline); // held at the actor file's breakHoldFrame
	bool IsTimelineFinished() const;
	bool IsRoaring() const { return StateParamOn("roaring"); }
	// phases: HP 0 before the last phase is the phase break, not death
	bool AtPhaseLine() const { return m_phases.AtPhaseLine(IsDead()); }
	void StartNextPhase(); // after its HP was refilled: the next phase, back into the fight once it has a target
	int Phase() const { return m_phases.Phase(); }
	// cutscenes: one of its timelines from the start (letGo: first let go of a held pose), the slam's dust at its feet
	void PlayCutsceneTimeline(const std::string& name, bool letGo);
	void EmitLandingDust();
	// tuning help: the next attack is this timeline (headless enemy_attack); the repeat key's press
	void ForceNextAttack(const std::string& timeline) { if (m_controller) m_controller->ForceNextAttack(timeline); }
	void CycleRepeatAttack();
	int RepeatAttackKey() const { return m_attackSet.RepeatKey(); } // -1 = none
	void DrawTuningUI(); // the F1 panel: test tools and read-outs (its numbers are its file's, edited in the editor)
	// headless (Engine/Core/Headless.h): read-only view for the tick log
	const char* HeadlessStateName() const;
	int HeadlessHp() const;
	int HeadlessStagger() const;
	float HeadlessFrame() const;

	// MotionTurner (a body with "tracking")
	void AimAtTarget(float yawOffsetDegrees) override { TurnTowardTarget(m_tracking.degreesPerFrame, yawOffsetDegrees); }
	float WindUpYawOffset() const override { return m_tracking.windUpYawOffset; }
	void KeepHeadTwist() override { m_neck.Keep(); }
	void TwistHead(float degrees) override { m_neck.Twist(degrees); }

private:
	VfxLibrary* m_vfx = nullptr;
	void SetupColliders();
	static void PlaceOnLimb(Skeleton& skeleton, BaseCollider* box, const ColliderDef& def);
	HitResult ClassifyHit(const std::vector<HitInfo>& hits);
	void BeforeBehavior(ActorRuntime& actor); // the body's own step each tick (lock-on, the move direction, its posts)
	// the parts' load, the timelines its states play and its attacks (AssembleParts), its update steps
	void LoadParts(const std::string& actorFile, std::vector<std::string>& problems);
	void AssembleParts();
	Timeline* LoadStateTimeline(const std::string& name); // its file, or a one-frame stand-in when the file is refused
	void UpdateComponentsInOldOrder(float deltaTime);
	void ReadVerdicts();
	void ApplyBodyReactions(float deltaTime);
	void UpdateCounterBoxes();
	void StartReaction(HitReaction::Kind kind); // every body reaction starts from the last blow
	void EmitSlamRing(DirectX::XMFLOAT3 center);
	float& SlamRadius();
	void PostToDirector(const char* id, const std::string& name);
	void TurnTowardTarget(float maxDegrees, float yawOffset = 0.0f);
	float DistanceToTarget() const;

	BodyDef m_def;
	bool m_loaded = false;
	std::string m_actorFile;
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

	AttackBoxes m_attackBoxes; // its attack colliders and its attack id (one per attack, or per box opening)
	std::string m_attackTag = "unknown";
	bool m_isCounter = false;
	SwingSide m_swing = SwingSide::Straight;
	std::unordered_map<const GameObject*, uint32_t> m_lastHitAttackId; // one hit per attacker per attack
	MotionMemory m_motionMemory;

	// the parts its file's own sections switch on
	std::unique_ptr<EnemyAIController> m_controller; // "controller"
	std::vector<std::string> m_stateTimelines;       // "timelines".states
	std::vector<std::pair<std::string, std::string>> m_heldTimelines; // "timelines".held: id, the timeline it holds at frame 0
	std::vector<std::string> m_attackNames;
	AttackSet m_attackSet;
	TimelineFile::Bindings m_timelineBindings;
	EnemyAttackEvents::Names m_directorEventNames;
	VerdictReactions m_verdictReactions;
	HitHolds m_holds;
	GroundSlam m_groundSlam;
	BaseCollider* m_slamHitbox = nullptr; // the attack box whose opening is the slam
	int m_slamIndex = -1;                 // its place in m_def.colliders: its radius is the slam ring's too
	BodyPhases m_phases;
	NeckTwist m_neck;
	bool m_hasTracking = false;
	TargetMoves::Tracking m_tracking;
	bool m_hasReactions = false;
	BodyReactionSet m_bodyReactions;
	BodyBlow m_lastBlow{};
	bool m_hasBlow = false;
	std::vector<int> m_bodyEvents; // Down, PhaseLeft, CounterReleased: their declarations in its file (-1 = not declared)
	bool m_counterReleased = false; // the Director let go of its counter hold: CounterReleased until Countered starts

	GameObject* m_target = nullptr;
	ParticleSystem* m_particles = nullptr;
	EventBoard* m_directorInbox = nullptr;
	std::string m_pendingAttack = "attack"; // what its attacking state plays: picked by its approach or its roar
	float m_strafeSign = 1.0f;              // +1 = to its right, -1 = left (its controller picks)
};
