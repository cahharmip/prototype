#pragma once
#include "../../Engine/Core/MaterialFile.h"
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/MeshRenderer.h"
#include "../../Engine/Component/CapsuleCollider.h"
#include "../../Engine/Component/Collider.h"
#include "../../Engine/Component/Animator.h"
#include "../../Engine/Component/Skeleton.h"
#include "../../Engine/Component/TimelinePlaylist.h"
#include "IAttacker.h"
#include "IHitReceiver.h"
#include "HitReaction.h"
#include "../Actor/Body/BodyReactionSet.h"
#include "../Actor/Body/ActorBody.h"
#include "../Actor/Runtime/ActorStats.h"
#include "../Actor/Runtime/Event.h"
#include "../Actor/Runtime/Motion.h"
#include "../Timeline/EnemyAttackEvents.h"
#include "../Timeline/ActorTimelines.h"
#include "../Timeline/EnemyAttackTest.h"
#include "../Timeline/TimelineFile.h"
#include "EnemyAIController.h"
#include <filesystem>
#include <unordered_map>
#include "../../Engine/Core/Headless.h"

class ParticleSystem;
class ActorRuntime;

class VfxLibrary;

class Enemy : public GameObject, public IAttacker, public IHitReceiver, public MotionOwner, public MotionTurner
{
public:
	// Strafing (cooldown) -> far: Approaching (run in) -> Attacking (the hooks)
	//                     -> in range: Roaring -> Attacking (the cycle)
	// PhaseBreak: its HP hit 0 in a phase before the last one: it holds its hurt pose and waits for the scene
	enum class State { Idle, Strafing, Approaching, Roaring, Attacking, Hurt, Countered, Dead, PhaseBreak };

	// S2a: its starting attributes (the enemy is not an actor file yet; enemy tuning JSON is out of tonight's scope)

	// no target (no player in the scene, the intro, look-dev): its states stay in Idle, nothing reads a target
	void SetTarget(GameObject* target) { m_target = target; }
	void SetParticles(ParticleSystem* particles) { m_particles = particles; }
	// SlamLanded goes here (the Director plays its dust), and each attack's beats (EnemyAttackEvents.h), EnemyRoar and
	// EnemyAttackEnded "<timeline>" (it left the attack: finished, countered, hurt or dead), so the camera can react
	void SetDirectorInbox(EventBoard* inbox) { m_directorInbox = inbox; }
	// every (event id, name) it can post, for the Director's load check of a row's when.name
	const EnemyAttackEvents::Names& DirectorEventNames() const { return m_directorEventNames; }
	// the attacks whose timeline file was refused: they never post their hits' names, so the Director skips its rows
	// naming them instead of refusing its whole file
	const std::vector<std::string>& RefusedAttacks() const { return m_refusedAttacks; }
	// its attacks: the files in its timeline folder except the ones its own states play (idle, hurt, run ...)
	static std::vector<std::string> AttackNames(const std::string& actorId);
	// Cutscenes (CutscenePlayer's bars; with no target its state machine stays in Idle or holds its phase break):
	// one of its timelines from the start (letGo: first let go of a held pose, as its phase break holds one)
	void PlayCutsceneTimeline(const std::string& name, bool letGo);
	void EmitLandingDust();   // the slam's dust ring at its feet
	bool IsTimelineFinished() const;
	bool IsRoaring() const { return m_state == State::Roaring; }
	// Phases (its actor file's "phases"). HP 0 before the last phase is the phase break, not death: hits stop
	// counting, it holds its hurt pose; a cutscene roars it, refills its HP and starts the next phase.
	bool AtPhaseLine() const { return IsDead() && m_phase < m_phaseCount; }
	int PhasesLeft() const override { return m_phaseCount > m_phase ? m_phaseCount - m_phase : 0; }
	void StartNextPhase(); // after its HP was refilled: the next phase, back into the fight once it has a target
	int Phase() const { return m_phase; }
	// Countered: the enemy holds its attacking frame (timeline frozen, attack boxes off) through the hit stop and
	// the slow motion; the Director tells it when the knockback starts, and it goes into Countered (hurt).
	void ReleaseCounterHold() override;
	void HoldForFury() override;
	void ReleaseFuryHold() override;
	DirectX::XMFLOAT3 BodyCenter() const override; // the chest (Spine2), world

	// IHitReceiver: only the Status resolver writes these attributes (Q-06); the enemy reads its verdicts from its board
	ActorStats* Stats() override { return &m_stats; }
	EventBoard* Events() override { return &m_events; }
	const char* StateName() const override;
	std::string AttackTag() const override { return std::string("enemy.") + m_pendingAttack; }
	bool StrikePoint(DirectX::XMFLOAT3& out) const override; // the centre of the attack box open now

	uint32_t GetAttackId() const override { return m_actionStatus.attackId; }
	bool IsAttackCollider(const BaseCollider* collider) const override
	{
		return ActorBody::RoleOf(m_colliders, m_body.colliders, collider) == ActorBody::ColliderRole::Attack;
	}

	Enemy();
	// Its states are its actor file's behavior; their Tasks drive it through the calls below. Call after Load, before
	// Init: the controller's actions, the events its body posts and every Task are checked here (false = refused).
	bool AttachActor(ActorRuntime* actor, std::vector<std::string>& problems);
	void TickBehavior(float deltaTime); // its behavior's step (EnemyBehaviorDriver, where its components run)
	static bool IsStateTimeline(const std::string& name); // one of the timelines its states play
	State CurrentState() const { return m_state; }
	void EnterState(State state) { m_state = state; }
	EnemyAIController& Ai() { return m_ai; }
	void PlayStateTimeline(const std::string& name, bool restart) { m_timeline_playlist->Play(name, restart); }
	void TrackTarget() { TurnTowardTarget(m_trackDegPerFrame); }
	void RunTowardTarget(float deltaTime); // along its facing while it turns, so it curves into the turn
	void StartStrafe(float side, const std::string& timeline);
	void StrafeStep(float deltaTime); // round the target to its side, facing it
	void SetPendingAttack(const std::string& name) { m_pendingAttack = name; }
	void StartPendingAttack();
	void EndPendingAttack(); // however it ends: the Director hears it
	void AnnounceRoar() { PostToDirector("EnemyRoar", ""); }
	void ClearCounterRelease() { m_characterStatus.isCountered = false; }
	void EnterPhaseBreak(const std::string& timeline);
	void HoldPhaseBreakPose(const std::string& timeline); // held at the actor file's breakHoldFrame

	// its body from the actor file's "body" section, by the same parser and loaders as any actor's body (ActorBody),
	// and its attacks from its timeline folder (ActorTimelines): false = refused, every problem in `problems`, nothing
	// of it may run. Call before Init.
	bool Load(const std::string& actorId, const std::string& actorFile, const ActorStats& fileStats, std::vector<std::string>& problems);
	float DefaultScale() const { return m_body.scale; }
	void Init(ID3D11Device* device) override;
	void Update(float deltaTime) override;
	bool IsDead() const { return m_stats.Value(m_hpSlot) <= 0.0f; }
	float GetHpRatio() const { return m_stats.Value(m_hpSlot) / m_stats.Max(m_hpSlot); }
	float GetStaggerRatio() const { return m_stats.Value(m_staggerSlot) / m_stats.Value(m_staggerMaxSlot); }
	void DrawTuningUI();
	// headless (Engine/Core/Headless.h): read-only view for the tick log, and the script's enemy_attack
	const char* HeadlessStateName() const { static const char* k[] = { "Idle", "Strafing", "Approaching", "Roaring", "Attacking", "Hurt", "Countered", "Dead", "PhaseBreak" }; return k[(int)m_state]; }
	int HeadlessHp() const { return (int)m_stats.Value(m_hpSlot); }
	int HeadlessStagger() const { return (int)m_stats.Value(m_staggerSlot); }
	float HeadlessFrame() const { return m_timeline_playlist->CurrentFrame(); }
	// the next attack (run-in or after a roar) is this timeline and the cooldown ends now; the enemy's own states bring it in
	// the effects its attacks' vfx bars play (the scene's library); none set = they play nothing
	void SetVfx(VfxLibrary* vfx) { m_vfx = vfx; }
	void ForceNextAttack(const std::string& timeline) { m_ai.ForceNextAttack(timeline); }
	// tuning help (enemy_attack_test.json): every attack is the same one, so a change can be watched again and again;
	// each call moves to the next attack (its timeline files, by name), after the last one it is off
	void CycleRepeatAttack();
	int RepeatAttackKey() const { return m_test.repeatKey; } // -1 = none (the file was refused)
	MeshRenderer* GetLookMesh() { return m_mesh; } // R05/R07: Materials panel (one material per slot)
	bool SaveMaterials() { return m_materials != nullptr && SaveMaterialSet(*m_materials); } // R09: the panel's Save
	bool MaterialFileLoaded() const { return m_materials != nullptr && m_materials->loaded; } // R09c: false = defaults shown

private:
	VfxLibrary* m_vfx = nullptr;
	struct ActionStatus
	{
		uint32_t attackId = 0; // written ONLY by the Attacking state OnEnter
	};

	struct CharacterStatus
	{
		bool isHurt = false;
		bool isCountered = false;
	};


	void SetupMaterial(ID3D11Device* device);
	void SetupCollider();
	void SetupAnimation();
	float DistanceToTarget() const;
	void TurnTowardTarget(float maxDegrees, float yawOffset = 0.0f);
	void UpdateHeadTwist(float deltaTime);
	// MotionOwner: what its attack files' tracking windows (registered motions) move and turn
	GameObject& MovedBody() override { return *this; }
	const GameObject* MotionTarget() const override { return m_target; }
	MotionMemory& Memory() override { return m_motion; }
	MotionTurner* Turner() override { return this; } // it has its own turn per frame, wind-up twist and neck
	void AimAtTarget(float yawOffsetDegrees) override { TurnTowardTarget(m_trackDegPerFrame, yawOffsetDegrees); }
	float WindUpYawOffset() const override { return m_strikeYawOffset; }
	void KeepHeadTwist() override { m_trackedThisFrame = true; }
	void TwistHead(float degrees) override { m_headTwistDeg = degrees * m_headTwistShare; }
	// The attack files while the game runs: a saved file is read again (its save time is checked every
	// m_test.fileCheckTicks) and plays from that attack's next start; a refused one leaves the old one playing
	void WatchAttackFiles();
	Timeline* LoadStateTimeline(const char* name); // its file, or a one-frame stand-in when the file is refused
	void ReloadAttack(size_t index);
	void UseReloadedAttack(const std::string& name);
	void UpdateAttackIds();
	void EmitSlamRing(DirectX::XMFLOAT3 center);
	void PostToDirector(const char* id, const std::string& name);
	EnemyAttackEvents::Names m_directorEventNames;
	std::vector<std::string> m_refusedAttacks;
	void MoveForward(float distance);
	void OrbitTarget(float arcLength);
	void StartFlinch();
	void StartReaction(HitReaction::Kind kind); // every body reaction starts from the last blow
	void ApplyBodyReactions(float deltaTime);
	void ReadVerdicts(); // its board: what the Status resolver decided last tick -> its own reactions

	MeshRenderer* m_mesh = nullptr;
	MaterialSet* m_materials = nullptr; // R09b: the shared set (ResourceManager), same objects in every scene
	Collider* m_collider = nullptr;
	// the actor file's body; F1 edits its collider numbers in memory and pushes them to the colliders
	ActorBody::BodyDef m_body;
	std::vector<BaseCollider*> m_colliders; // m_body.colliders order
	// its attack colliders (the body's "attack" role, file order): the boxes its attack files turn on by id
	std::vector<BaseCollider*> m_attackBoxes;
	std::vector<bool> m_attackBoxWasOn;           // m_attackBoxes order: last frame's enabled, for UpdateAttackIds
	BaseCollider* m_slamHitbox = nullptr;         // the attack box whose opening drops the dust ring
	int m_slamIndex = -1;                         // its place in m_body.colliders: its radius is the slam ring's too
	float& SlamRadius();
	bool m_counterHold = false;
	bool m_furyHold = false; // HoldForFury .. ReleaseFuryHold: no time for its states, frozen pose, no attack
	int m_counterHoldFrames = 0;                  // safety: released by itself after kCounterHoldMaxFrames
	static constexpr int kCounterHoldMaxFrames = 240;
	static constexpr int kFuryHoldFreezeFrames = 2; // re-armed every held tick: only ReleaseFuryHold ends the hold
	int m_phase = 1;
	int m_phaseCount = 1;                   // the actor file's phases (none listed: one, its HP 0 is its death)
	float m_phaseBreakHoldFrame = 10.0f;    // the hurt clip's frame it holds in a phase break (the actor file's)
	static constexpr int kHeldForever = 1 << 30; // a freeze only a cutscene's letGo ends
	// Counter box: its "counter" colliders (a bigger capsule round the body, hit only by counter moves, the knee) are
	// on only while it attacks. Makes a counter land when the knee comes near, instead of having to touch the exact
	// body-part hurtboxes. TUNE in F1 > Enemy > Counter box (the first one).
	void UpdateCounterBox();
	Skeleton* m_skeleton = nullptr;
	Animator* m_animator = nullptr;
	TimelinePlaylist* m_timeline_playlist = nullptr;
	State m_state = State::Idle; // set by the Task its behavior entered (its state for the C++ that asks)
	ActorRuntime* m_actor = nullptr; // its actor file's runtime: its behavior, input actions, event board
	std::vector<int> m_bodyEvents; // kBodyEvents order: their declarations in its actor file

	GameObject* m_target = nullptr;

	ActionStatus m_actionStatus;
	CharacterStatus m_characterStatus;
	ActorStats m_stats; // hp, stagger, staggerMax (declared in the constructor)
	int m_hpSlot = -1, m_staggerSlot = -1, m_staggerMaxSlot = -1;
	EventBoard m_events;
	EventBoard* m_directorInbox = nullptr;

	float m_moveSpeed = 1.0f;
	float m_trackDegPerFrame = 6.0f;
	MotionMemory m_motion;
	ParticleSystem* m_particles = nullptr;
	int m_slamRingPoints = 16;   // bursts around the edge: the ring shows the slam radius
	EnemyAIController m_ai;                  // its decisions: cooldown, roar or run in, strafe side, the next attack
	std::string m_pendingAttack = "attack"; // what Attacking plays: picked by Approaching (run-in) or Roaring (cycle)

	// Movement between attacks (the run / strafe clips are in place, so the code moves the body)
	float m_runSpeed = 5.0f;        // TUNE: world units / s, match the feet
	float m_strafeSpeed = 1.5f;     // TUNE: world units / s around the player
	float m_strafeSign = 1.0f;      // +1 = to the enemy's right, -1 = left (picked at random)
	bool m_flipStrafe = false;      // F1: if the body slides against the legs, tick this

	// Stagger: hits fill the gauge (the stagger attribute, written by the Status resolver); full -> Hurt state.
	// Below that a hit only bends the spine (flinch).

	// The swipe's wind-up turn (its reach and warp are its tracking window's numbers in the attack file)
	float m_strikeYawOffset = 45.6f; // TUNE: the slam lands -45.6 deg off the facing (measured in-engine, 10/25), so the body aims +45.6
	// Face stays on the target while the body twists (neck counter-rotation, wind-up only)
	DirectX::XMFLOAT3 m_headTwistAxis{ 0.0f, 1.0f, 0.0f }; // TUNE by eye: neck-local axis that turns the head left/right
	float m_headTwistShare = 1.0f;       // 1 = cancel the whole body offset; flip the sign if the head turns the wrong way
	float m_headReturnDegPerSec = 300.0f; // after the lock: how fast the head follows the body into the slam
	float m_headTwistDeg = 0.0f;
	bool m_trackedThisFrame = false;
	bool m_headTwistApplied = false;

	// TODO: replace with the real bone name from the monster_model.fbx skeleton.
	std::string m_neckBoneName = "mixamorig:Neck";

	// its actor file's "reactions": the push swing and the body reactions (the bone bend). The hit lambda keeps the
	// last blow (which way it carries the body, which way the body faced); the verdict starts the reactions from it
	std::string m_actorFile;
	BodyReactionSet m_bodyReactions;
	BodyBlow m_lastBlow{};
	bool m_hasBlow = false;
	std::unordered_map<const GameObject*, uint32_t> m_lastHitAttackId;

	// its attacks: one per file in its timeline folder, sorted by name (ActorTimelines::NamesOf), so the Director's
	// beats are added in one stable order
	std::string m_actorId;
	std::vector<std::string> m_attackNames;
	struct AttackFile
	{
		std::string path;
		std::filesystem::file_time_type stamp{}; // the save time it was read at
		TimelineFile::Doc doc;                   // what plays now
		Timeline* reloaded = nullptr;            // a newer file, waiting for this attack's next start
		TimelineFile::Doc reloadedDoc;
	};
	std::vector<AttackFile> m_attackFiles;
	std::vector<AttackHits::Attack> m_attacks; // the same order: the hits the Director's beats were placed from
	TimelineFile::Bindings m_timelineBindings; // kept: a reloaded file binds to the same colliders and functions
	EnemyAttackTest::Tuning m_test;
	int m_fileCheckTick = 0;
	int m_repeatAttack = -1;                           // index into m_attackNames, -1 = its own picks
};