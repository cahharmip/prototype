#pragma once
#include "../../Engine/Core/MaterialFile.h"
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/MeshRenderer.h"
#include "../../Engine/Component/Animator.h"
#include "../../Engine/Component/Skeleton.h"
#include "../../Engine/Component/TimelinePlaylist.h"
#include "../../Engine/Component/Collider.h"
#include "../../Engine/Component/StateMachine.h"
#include "../../Game/GameObject/IAttacker.h"
#include "../../Engine/Component/BlendSpaceTrack.h"

class CameraComponent;
class Enemy;

class Player : public GameObject, public IAttacker
{
public:
	enum class State {Neutral, Moving, Attacking, Countering, Dodging, Hurt, Dead};
	
	static constexpr int kMaxHp = 5;

	Player();

	void Init(ID3D11Device* device) override;
	void Update(float deltaTime) override;

	// Movement is camera-relative, so Player needs to read the camera's current yaw. DemoScene owns the lifetime.
	void SetCamera(CameraComponent* camera) { m_camera = camera; }
	// Scripted (title, intro): the keys are ignored, the player moves along `dir` (world, length 1 or 0) as if
	// it were held. Same states, so he runs / turns / stops exactly as with the keys.
	void SetScripted(bool scripted) { m_scripted = scripted; }
	void SetScriptedMove(DirectX::XMFLOAT3 dir) { m_scriptedMove = dir; }
	void SetLockTarget(GameObject* target) { m_lockTarget = target; }
	bool IsLockedOn() const { return m_characterStatus.isLockedOn; }
	// which arm is striking now: -1 left fist (jab, hook), +1 right fist (cross, leap), 0 neither (knee, nothing)
	DirectX::XMFLOAT3 KneePosition() const { return m_kneeHitbox->GetCenterPosition(); } // the knee joint (counter)
	float StrikeSide() const { return m_leftFistHitbox->IsEnabled() ? -1.0f : m_rightFistHitbox->IsEnabled() ? 1.0f : 0.0f; }

	//TODO: temp stand-in for Status Resolver, merge later
	void RequestHurt() { m_characterStatus.isHurt = true; }

	uint32_t GetAttackId() const override { return m_actionStatus.attackId; }

	bool IsAttackCollider(const BaseCollider* collider) const override
	{
		return collider != nullptr && (collider == m_leftFistHitbox || collider == m_rightFistHitbox || collider == m_kneeHitbox);
	}
	bool IsCounterAttack() const override { return m_stateMachine->GetCurrentState() == State::Countering; }
	bool IsDead() const { return m_characterStatus.hp <= 0; }
	float GetHpRatio() const { return (float)m_characterStatus.hp / kMaxHp; }

	void DrawTuningUI(); // F1 > Player: fist / knee hitbox size
	MeshRenderer* GetLookMesh() { return m_meshRenderer; } // R05/R07: Materials panel (one material per slot)
	bool SaveMaterials() { return m_materials != nullptr && SaveMaterialSet(*m_materials); } // R09: the panel's Save
	bool MaterialFileLoaded() const { return m_materials != nullptr && m_materials->loaded; } // R09c: false = defaults shown

private:
	struct ActionStatus
	{
		bool inCancelWindow = false;
		uint32_t attackId = 0; // written ONLY by the Attacking state onEnter
		bool hasCounterArmor = false;
		bool inDodgeWindow = false;
	};

	struct CharacterStatus
	{
		bool isHurt = false;
		int hp = kMaxHp;
		bool isLockedOn = true;
	};

	// Input buffer: the last action press is remembered for m_bufferFrames, so a press a little BEFORE the state
	// allows it (e.g. just before the cancel window opens) still happens when it does. One slot: the newest press
	// replaces the older one. Used up when the action starts, cleared when the player is hit.
	enum class BufferedAction { None, Attack, Dodge, Counter };
	struct InputBuffer
	{
		BufferedAction action = BufferedAction::None;
		int framesLeft = 0;
	};

	struct InputStatus
	{
		DirectX::XMFLOAT3 moveDir{ 0.0f, 0.0f, 0.0f };
		bool attackPressed = false;
		bool lockOnPressed = false;
		bool counterPressed = false;
		bool dodgePressed = false;
	};

	void LoadAssets();
	void SetupMaterial(ID3D11Device* device);
	void SetupCollider();
	void SetupAnimation();
	void SetupStateMachine();

	// Bare-fist hitboxes: a capsule that starts at a joint and reaches FORWARD along the limb (forearm -> fist,
	// thigh -> knee), so it covers a little air in front of the fist: easy to land, still reads as contact.
	struct StrikeBox
	{
		float reach;   // world units past the joint where the capsule ends (front edge = reach + radius)
		float back;    // world units past the joint where it starts
		float radius;
	};
	void PlaceStrikeBox(CapsuleCollider* box, const StrikeBox& size, const char* fromBone, const char* jointBone);

	void ReadInput();
	void UpdateInputBuffer();
	bool IsBuffered(BufferedAction action) const { return m_inputBuffer.action == action && m_inputBuffer.framesLeft > 0; }
	void ConsumeBuffer() { m_inputBuffer = InputBuffer{}; }
	bool IsMoveHeld() const { return m_inputStatus.moveDir.x * m_inputStatus.moveDir.x + m_inputStatus.moveDir.z * m_inputStatus.moveDir.z > 0.0f; }
	void MoveAlongInput(float deltaTime);
	void UpdateLockOn();
	void FaceLockTarget();                                   // snap (kept for anything that must face at once)
	void TurnTowardLockTarget(float deltaTime, float speed); // slerp toward the lock target (nothing if not locked)
	void TurnToward(float targetYawDeg, float deltaTime, float speed);
	float DistanceToLockTarget() const;
	bool UseStrafe() const { return m_characterStatus.isLockedOn && m_lockTarget != nullptr; }
	DirectX::XMFLOAT2 LocalMoveDir() const; // the move input in the player's own frame: (right, forward)
	void StartStrikeStep();
	void UpdateStrikeStep();
	bool WantsLeap() const;  // an opener with the target past the jab's step-in, within m_leapRangeMax
	void UpdateLeapPull();

	MeshRenderer* m_meshRenderer = nullptr;
	Collider* m_collider = nullptr;
	CapsuleCollider* m_leftFistHitbox = nullptr;  // jab, hook
	CapsuleCollider* m_rightFistHitbox = nullptr; // cross
	CapsuleCollider* m_kneeHitbox = nullptr;      // counter knee
	StrikeBox m_fistBox{ 0.20f, 0.05f, 0.12f };
	StrikeBox m_kneeBox{ 0.12f, -0.05f, 0.15f };
	int m_comboStep = 0; // 0 jab, 1 cross, 2 hook
	float m_strikeRange = 2.15f;     // centre-to-centre distance the step-in aims for: just outside the pushbox (2.1) (TUNE in F1 > Player)
	float m_strikeAssistMax = 1.0f;  // the most it will step in or out
	int m_strikeStepFramesLeft = 0;
	// Leap punch (opener from far away): played instead of the jab when the target is farther than the jab can
	// step in (m_strikeRange + m_strikeAssistMax = 3.15) and no farther than m_leapRangeMax. Its flight (clip f10-26,
	// contact f26) pulls him to the target so the fist lands at m_strikeRange.
	// m_leapRangeMax = (strike range 2.15 + counter knockback 2.0) x 1.4 = 5.8 (TUNE in F1 > Player)
	bool m_isLeaping = false;
	float m_leapRangeMax = 7.0f;
	float m_leapEased = 0.0f; // how much of the flight is done (0..1), last frame
	CapsuleCollider* m_bodyHurtbox = nullptr;
	SphereCollider* m_perfectDodgeHitbox = nullptr;
	Skeleton* m_skeleton = nullptr;
	Animator* m_animator = nullptr;
	StateMachine<State>* m_stateMachine = nullptr;
	TimelinePlaylist* m_timeline_playlist = nullptr;
	CameraComponent* m_camera = nullptr;
	float m_moveSpeed = 4.0f;
	// Turning: the yaw slerps toward where it should face. Speed = 1/s of an exponential approach (frame-rate
	// independent): 12 = ~90% of the turn in 0.19 s. Actions turn faster so a punch still lands on the target.
	float m_turnSpeed = 12.0f;
	float m_actionTurnSpeed = 30.0f;
	BlendSpaceTrack* m_strafeTrack = nullptr; // locked-on movement; owned by its timeline
	
	// Dodge: direction is fixed when the dodge begins; m_dodgeEased = how much of the distance is done
	float m_dodgeEased = 0.0f;
	DirectX::XMFLOAT3 m_dodgeDir{ 0.0f, 0.0f, 1.0f };
	float m_dodgeDistance = 3.0f;
	// F02. The only dodge clip is a hop to the character's LEFT. Rather than play it sideways to its travel, the
	// body turns at the start so its left = the dodge direction (the clip reads right for any direction).
	bool m_dodgeFacesClip = true;     // TUNE: off = old look (keeps facing, clip may lean the wrong way)
	bool m_neutralBackstep = true;    // TUNE: no stick = step AWAY from the target (Souls / DMC), off = hop left
	DirectX::XMFLOAT3 NeutralDodgeDirection() const;

	GameObject* m_lockTarget = nullptr;
	std::unordered_map<const GameObject*, uint32_t> m_lastHitAttackId;

	InputStatus m_inputStatus{};
	bool m_scripted = false;
	DirectX::XMFLOAT3 m_scriptedMove{ 0.0f, 0.0f, 0.0f };
	InputBuffer m_inputBuffer{};
	int m_bufferFrames = 10; // ~0.17 s at 60 fps (TUNE in F1 > Player)
	ActionStatus m_actionStatus{};
	CharacterStatus m_characterStatus{};

	const std::string m_modelPath = "Game/Assets/Model/fighter_model.model";
	const std::string m_materialPath = "Game/Assets/Materials/fighter.mat.json"; // R09
	MaterialSet* m_materials = nullptr; // R09b: the shared set (ResourceManager), same objects in every scene
};