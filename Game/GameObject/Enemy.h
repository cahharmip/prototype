#pragma once
#include "../../Engine/Core/MaterialFile.h"
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/MeshRenderer.h"
#include "../../Engine/Component/CapsuleCollider.h"
#include "../../Engine/Component/Collider.h"
#include "../../Engine/Component/Animator.h"
#include "../../Engine/Component/Skeleton.h"
#include "../../Engine/Component/TimelinePlaylist.h"
#include "../../Engine/Component/StateMachine.h"
#include "IAttacker.h"
#include "IHitReceiver.h"
#include "HitReaction.h"
#include "../Actor/Body/ActorBody.h"
#include "../Actor/Runtime/Attributes.h"
#include "../Actor/Runtime/Event.h"
#include "../Actor/Runtime/Motion.h"
#include "../Timeline/EnemyAttackEvents.h"
#include "../Timeline/ActorTimelines.h"
#include "../Timeline/EnemyAttackTest.h"
#include "../Timeline/TimelineFile.h"
#include <filesystem>
#include <unordered_map>
#include <random>
#include "../../Engine/Core/Headless.h"

class ParticleSystem;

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
	// Intro (DemoScene drives it; the enemy has no target yet, so its state machine stays in Idle):
	void PlayIntroHold();     // the roar's first loud frame, held: the pose while it falls
	void PlayIntroRoar();     // the roar (cut, see m_roarClipIn / Out)
	void EmitLandingDust();   // the slam's dust ring at its feet
	bool IsTimelineFinished() const;
	bool IsRoaring() const { return m_stateMachine->GetCurrentState() == State::Roaring; }
	// Phases (the phase 2 mockup; DemoScene drives the cutscene between them). HP 0 before the last phase is the
	// phase break, not death: hits stop counting, it holds its hurt pose, the scene roars it and refills its HP.
	bool AtPhaseLine() const { return IsDead() && m_phase < kPhases; }
	void PlayPhaseRoar();  // the held hurt pose lets go into the roar
	void StartNextPhase(); // after its HP was refilled: the next phase, back into the fight once it has a target
	int Phase() const { return m_phase; }
	// Countered: the enemy holds its attacking frame (timeline frozen, attack boxes off) through the hit stop and
	// the slow motion; the Director tells it when the knockback starts, and it goes into Countered (hurt).
	void ReleaseCounterHold() override;
	void HoldForFury() override;
	void ReleaseFuryHold() override;
	DirectX::XMFLOAT3 BodyCenter() const override; // the chest (Spine2), world

	// IHitReceiver: only the Status resolver writes these attributes (Q-06); the enemy reads its verdicts from its board
	AttributeSet* Attributes() override { return &m_attributes; }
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

	// its body from the actor file's "body" section, by the same parser and loaders as any actor's body (ActorBody),
	// and its attacks from its timeline folder (ActorTimelines): false = refused, every problem in `problems`, nothing
	// of it may run. Call before Init.
	bool Load(const std::string& actorId, const std::string& actorFile, const AttributeSet& fileAttributes, std::vector<std::string>& problems);
	float DefaultScale() const { return m_body.scale; }
	void Init(ID3D11Device* device) override;
	void Update(float deltaTime) override;
	bool IsDead() const { return m_attributes.Value(m_hpSlot) <= 0.0f; }
	float GetHpRatio() const { return m_attributes.Value(m_hpSlot) / m_attributes.Max(m_hpSlot); }
	float GetStaggerRatio() const { return m_attributes.Value(m_staggerSlot) / m_attributes.Value(m_staggerMaxSlot); }
	void DrawTuningUI();
	// headless (Engine/Core/Headless.h): read-only view for the tick log, and the script's enemy_attack
	const char* HeadlessStateName() const { static const char* k[] = { "Idle", "Strafing", "Approaching", "Roaring", "Attacking", "Hurt", "Countered", "Dead", "PhaseBreak" }; return k[(int)m_stateMachine->GetCurrentState()]; }
	int HeadlessHp() const { return (int)m_attributes.Value(m_hpSlot); }
	int HeadlessStagger() const { return (int)m_attributes.Value(m_staggerSlot); }
	float HeadlessFrame() const { return m_timeline_playlist->CurrentFrame(); }
	// the next attack (run-in or after a roar) is this timeline and the cooldown ends now; the enemy's own states bring it in
	// the effects its attacks' vfx bars play (the scene's library); none set = they play nothing
	void SetVfx(VfxLibrary* vfx) { m_vfx = vfx; }
	void ForceNextAttack(const std::string& timeline) { m_headlessAttack = timeline; m_attackCooldown = 0.0f; }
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
	void SetupStateMachine();
	bool CanStartAttack() const;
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
	void ReloadAttack(size_t index);
	void UseReloadedAttack(const std::string& name);
	void UpdateAttackIds();
	void EmitSlamRing(DirectX::XMFLOAT3 center);
	void PostToDirector(const char* id, const std::string& name);
	EnemyAttackEvents::Names m_directorEventNames;
	std::vector<std::string> m_refusedAttacks;
	const char* PickAttack();
	void MoveForward(float distance);
	void OrbitTarget(float arcLength);
	void StartFlinch();
	void UpdateFlinch(float deltaTime);
	void StartLean(HitReaction::Kind kind);
	void ApplyModelBend(float progress, HitReaction::Kind kind);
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
	static constexpr int kPhases = 2;                  // debt: a mockup number, belongs in the enemy's actor file
	static constexpr float kPhaseBreakHoldFrame = 10.0f; // the hurt clip's frame it holds in the phase break
	static constexpr int kHeldForever = 1 << 30;       // a freeze only PlayPhaseRoar ends
	// Counter box: its "counter" colliders (a bigger capsule round the body, hit only by counter moves, the knee) are
	// on only while it attacks. Makes a counter land when the knee comes near, instead of having to touch the exact
	// body-part hurtboxes. TUNE in F1 > Enemy > Counter box (the first one).
	void UpdateCounterBox();
	Skeleton* m_skeleton = nullptr;
	Animator* m_animator = nullptr;
	TimelinePlaylist* m_timeline_playlist = nullptr;
	StateMachine<State>* m_stateMachine = nullptr;

	GameObject* m_target = nullptr;

	ActionStatus m_actionStatus;
	CharacterStatus m_characterStatus;
	AttributeSet m_attributes; // hp, stagger, staggerMax (declared in the constructor)
	int m_hpSlot = -1, m_staggerSlot = -1, m_staggerMaxSlot = -1;
	EventBoard m_events;
	EventBoard* m_directorInbox = nullptr;

	float m_moveSpeed = 1.0f;
	float m_attackRange = 4.0f;
	float m_attackCooldownTime = 1.0f;
	float m_attackCooldown = 10.0f;
	float m_trackDegPerFrame = 6.0f;
	MotionMemory m_motion;
	ParticleSystem* m_particles = nullptr;
	int m_slamRingPoints = 16;   // bursts around the edge: the ring shows the slam radius
	int m_nextAttack = 0;        // cycles through the attacks
	int m_forcedAttack = -1;     // F1 -> Enemy -> Next attack: -1 = cycle, else always this one (for recording)
	const char* m_pendingAttack = "attack"; // what Attacking plays: set by Approaching (run-in) or Roaring (cycle)

	// Movement between attacks (the run / strafe clips are in place, so the code moves the body)
	float m_runSpeed = 5.0f;        // TUNE: world units / s, match the feet
	float m_runInDistance = 2.5f;   // TUNE: Approaching stops and hooks at this distance
	float m_strafeSpeed = 1.5f;     // TUNE: world units / s around the player
	float m_strafeSign = 1.0f;      // +1 = to the enemy's right, -1 = left (picked at random)
	bool m_flipStrafe = false;      // F1: if the body slides against the legs, tick this
	std::mt19937 m_rng{ Headless::Active() ? Headless::Seed() : std::random_device{}() }; // headless: --seed fixes the strafe side and the run-in attack pick
	// headless enemy_attack: the forced timeline waits here until the next attack pick, which then uses it
	void ApplyHeadlessAttack() { if (m_headlessAttack.empty()) return; m_headlessPending = m_headlessAttack; m_headlessAttack.clear(); m_pendingAttack = m_headlessPending.c_str(); }
	std::string m_headlessAttack, m_headlessPending; // m_pendingAttack points into m_headlessPending
	int m_roarClipIn = 40;          // TUNE: the roar clip is 324 frames (5.4 s); this plays 40..160 (2 s) before an attack
	int m_roarClipOut = 160;

	// Stagger: hits fill the gauge (the stagger attribute, written by the Status resolver); full -> Hurt state.
	// Below that a hit only bends the spine (flinch).
	float m_flinchTime = -1.0f;     // game seconds since the flinch started, not counting a hit stop; < 0 = none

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
	std::string m_bendBoneName = "mixamorig:Spine"; // hurt / countered / flinch bend (was mixamorig:LeftLeg)
	std::string m_twistBoneName = "mixamorig:Spine2"; // the chest turn on a side blow
	std::string m_headBoneName = "mixamorig:Head";    // the head snap (the neck carries the swipe's own twist)

	// Directional reactions (enemy_reactions.json): the hit lambda reads which way each blow carries it (m_lastHit);
	// a reaction that starts keeps that blow's lean until it is over, so a later hit never swings a bend mid-way
	HitReaction::Tuning m_reactions;
	HitReaction::Lean m_lastHit;
	HitReaction::Lean m_lean[(int)HitReaction::Kind::Count];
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
	TimelineFile::Bindings m_attackBindings;   // kept: a reloaded file binds to the same colliders and functions
	EnemyAttackTest::Tuning m_test;
	int m_fileCheckTick = 0;
	int m_repeatAttack = -1;                           // index into m_attackNames, -1 = its own picks
};