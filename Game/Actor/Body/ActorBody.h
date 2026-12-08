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
#include "TimelineFreezes.h"
#include "NeckTwist.h"
#include "TargetMoves.h"
#include "DamageReactions.h"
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
class SignalBoard;
class MeshRenderer;
class ParticleSystem;
class Skeleton;
class TimelinePlaylist;
class VfxLibrary;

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
		std::string from, joint;
		float reach = 0.0f, back = 0.0f;
		std::string bone;
		float halfHeight = 0.0f;
		DirectX::XMFLOAT3 axis{ 0.0f, 1.0f, 0.0f };
		DirectX::XMFLOAT3 offset{};
		std::string betweenA, betweenB;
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
		std::string lockOnAction, moveAction;
		std::string centerBone;
		bool newAttackPerBoxOpening = false;
		bool behaviorInBody = false;
		std::vector<ColliderDef> colliders;
	};

	static bool ParseBody(const std::string& actorText, BodyDef& def, std::vector<std::string>& problems);
	static bool ParseBodyFile(const std::string& actorFile, BodyDef& def, std::vector<std::string>& problems);
	static bool LoadBodyFiles(const BodyDef& def, MeshRenderer& mesh, MaterialSet*& materials, std::vector<std::string>& problems);
	static std::vector<BaseCollider*> BuildColliders(Collider& collider, Skeleton& skeleton, const std::vector<ColliderDef>& defs);
	static void SetRadius(BaseCollider* box, float radius);
	static std::optional<ColliderRole> RoleOf(const std::vector<BaseCollider*>& boxes, const std::vector<ColliderDef>& defs, const BaseCollider* collider);
	static bool PassesThrough(const std::vector<BaseCollider*>& boxes, const std::vector<ColliderDef>& defs, const BaseCollider* collider,
		const IAttacker& attacker);
	static void SetCounterBoxes(const std::vector<BaseCollider*>& boxes, const std::vector<ColliderDef>& defs, bool on);
	static HitType HitTypeOf(const std::string& hitType);
	static std::vector<std::string> AttackNamesOf(const std::string& actorId, const std::string& actorFile);

	bool Load(const std::string& actorFile, std::vector<std::string>& problems);
	static bool CheckBodyText(const std::string& actorText, std::vector<std::string>& problems);
	void Init(ID3D11Device* device) override;
	void Assemble();
	void AttachActor(ActorRuntime* actor);
	bool BindParts(std::vector<std::string>& problems);
	ActorRuntime* Actor() const { return m_actor; }
	float DefaultScale() const { return m_def.scale; }
	void Update(float deltaTime) override;

	BodyMotor* Motor() const { return m_motor; }
	Animator* GetAnimator() const { return m_animator; }
	TimelinePlaylist* Playlist() const { return m_playlist; }
	BaseCollider* FindCollider(const std::string& id) const;
	bool HasClip(const std::string& id) const;
	TimelineFile::Bindings FileBindings();
	void SetVfx(VfxLibrary* vfx) { m_vfx = vfx; }

	void BeginAttack(const std::string& tag, bool isCounter, SwingSide swing);
	void EndCounter() { m_isCounter = false; }

	uint32_t GetAttackId() const override { return m_attackBoxes.AttackId(); }
	bool IsAttackCollider(const BaseCollider* collider) const override;
	bool IsCounterAttack() const override { return m_isCounter; }
	std::string AttackTag() const override;
	GameObject* CurrentTarget() const override;
	float StrikeSide() const override;
	SwingSide CurrentSwing() const override { return m_swing; }
	bool StrikePoint(DirectX::XMFLOAT3& out) const override;

	ActorStats* Stats() override;
	const EffectSet* Effects() const override;
	SignalBoard* Signals() override;
	const char* StateName() const override;
	const char* ActorId() const override;
	DirectX::XMFLOAT3 BodyCenter() const override;
	int PhasesLeft() const override { return m_phases.PhasesLeft(); }
	void EndCounterFreeze() override;
	void FreezeForFury() override;
	void EndFuryFreeze() override;

	GameObject& MovedBody() override { return *this; }
	const GameObject* MotionTarget() const override;
	MotionMemory& Memory() override { return m_motionMemory; }
	MotionTurner* Turner() override { return m_hasTracking ? this : nullptr; }

	MeshRenderer* GetLookMesh() const { return m_mesh; }
	bool SaveMaterials() { return m_materials != nullptr && SaveMaterialSet(*m_materials); }
	bool MaterialFileLoaded() const { return m_materials != nullptr && m_materials->loaded; }

	static constexpr const char* kHpStat = "hp";
	bool IsDead() const;

	void SetTarget(GameObject* target) { m_target = target; }
	void SetParticles(ParticleSystem* particles) { m_particles = particles; }
	void SetDirectorInbox(SignalBoard* inbox) { m_directorInbox = inbox; }
	const EnemyAttackEvents::Names& DirectorEventNames() const { return m_directorEventNames; }
	const std::vector<std::string>& RefusedAttacks() const { return m_attackSet.Refused(); }
	bool HasController() const { return m_controller != nullptr; }
	EnemyAIController& Ai() { return *m_controller; }
	bool StateParamOn(const char* paramId) const;
	bool IsStateTimeline(const std::string& name) const;
	void PlayStateTimeline(const std::string& name, bool restart);
	void TrackTarget() { TurnTowardTarget(m_tracking.degreesPerFrame); }
	void RunTowardTarget(float deltaTime, float speed);
	void StartStrafe(float side, const std::string& timeline);
	void StrafeStep(float deltaTime, float speed);
	void SetPendingAttack(const std::string& name) { m_pendingAttack = name; }
	void StartPendingAttack();
	void EndPendingAttack();
	void AnnounceRoar() { PostToDirector("EnemyRoar", ""); }
	void ClearCounterRelease() { m_counterReleased = false; }
	void EnterPhaseBreak(const std::string& timeline);
	void HoldPhaseBreakPose(const std::string& timeline);
	bool IsTimelineFinished() const;
	bool IsRoaring() const { return StateParamOn("roaring"); }
	bool AtPhaseLine() const { return m_phases.AtPhaseLine(IsDead()); }
	void StartNextPhase();
	int Phase() const { return m_phases.Phase(); }
	void PlayCutsceneTimeline(const std::string& name, bool letGo);
	void EmitLandingDust();
	void ForceNextAttack(const std::string& timeline) { if (m_controller) m_controller->ForceNextAttack(timeline); }
	void CycleRepeatAttack();
	int RepeatAttackKey() const { return m_attackSet.RepeatKey(); }
	void DrawTuningUI();
	const char* HeadlessStateName() const;
	int HeadlessHp() const;
	int HeadlessStagger() const;
	float HeadlessFrame() const;

	void AimAtTarget(float yawOffsetDegrees) override { TurnTowardTarget(m_tracking.degreesPerFrame, yawOffsetDegrees); }
	float WindUpYawOffset() const override { return m_tracking.windUpYawOffset; }
	void KeepHeadTwist() override { m_neck.Keep(); }
	void TwistHead(float degrees) override { m_neck.Twist(degrees); }

private:
	VfxLibrary* m_vfx = nullptr;
	void SetupColliders();
	static void PlaceOnLimb(Skeleton& skeleton, BaseCollider* box, const ColliderDef& def);
	HitResult ClassifyHit(const std::vector<HitInfo>& hits);
	void BeforeBehavior(ActorRuntime& actor);
	void LoadParts(const std::string& actorFile, std::vector<std::string>& problems);
	void AssembleParts();
	Timeline* LoadStateTimeline(const std::string& name);
	void UpdateComponents(float bodyTime);
	void UpdateComponentsInOldOrder(float deltaTime);
	void UpdateFreezes(bool getsTimeUnderFury);
	void UpdateAttackBoxes(bool boxesOff);
	void ReadDamageSignals();
	void ApplyBodyReactions(float deltaTime);
	void UpdateCounterBoxes();
	void StartReaction(HitReaction::Kind kind);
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
	MaterialSet* m_materials = nullptr;
	std::vector<BaseCollider*> m_colliders;

	AttackBoxes m_attackBoxes;
	std::string m_attackTag = "unknown";
	bool m_isCounter = false;
	SwingSide m_swing = SwingSide::Straight;
	std::unordered_map<const GameObject*, uint32_t> m_lastHitAttackId;
	MotionMemory m_motionMemory;

	std::unique_ptr<EnemyAIController> m_controller;
	std::vector<std::string> m_stateTimelines;
	std::vector<std::pair<std::string, std::string>> m_heldTimelines;
	std::vector<std::string> m_attackNames;
	AttackSet m_attackSet;
	TimelineFile::Bindings m_timelineBindings;
	EnemyAttackEvents::Names m_directorEventNames;
	DamageReactions m_damageReactions;
	TimelineFreezes m_freezes;
	GroundSlam m_groundSlam;
	BaseCollider* m_slamHitbox = nullptr;
	int m_slamIndex = -1;
	BodyPhases m_phases;
	NeckTwist m_neck;
	bool m_hasTracking = false;
	TargetMoves::Tracking m_tracking;
	bool m_hasReactions = false;
	BodyReactionSet m_bodyReactions;
	BodyBlow m_lastBlow{};
	bool m_hasBlow = false;
	std::vector<int> m_bodySignals;
	bool m_counterReleased = false;

	GameObject* m_target = nullptr;
	ParticleSystem* m_particles = nullptr;
	SignalBoard* m_directorInbox = nullptr;
	std::string m_pendingAttack = "attack";
	float m_strafeSign = 1.0f;
};
