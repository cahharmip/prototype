#pragma once
#include "../../Engine/Core/GameObject.h"
#include "../../Engine/Component/MeshRenderer.h"
#include "../../Engine/Component/Animator.h"
#include "../../Engine/Component/Skeleton.h"
#include "../../Engine/Component/TimelinePlaylist.h"
#include "../../Engine/Component/Collider.h"
#include "../../Engine/Component/StateMachine.h"
#include "../../Game/GameObject/IAttacker.h"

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
	void SetLockTarget(GameObject* target) { m_lockTarget = target; }
	bool IsLockedOn() const { return m_characterStatus.isLockedOn; }

	//TODO: temp stand-in for Status Resolver, merge later
	void RequestHurt() { m_characterStatus.isHurt = true; }

	uint32_t GetAttackId() const override { return m_actionStatus.attackId; }

	bool IsAttackCollider(const BaseCollider* collider) const override { return collider == m_swordHitbox; }
	bool IsCounterAttack() const override { return m_stateMachine->GetCurrentState() == State::Countering; }
	bool IsDead() const { return m_characterStatus.hp <= 0; }
	float GetHpRatio() const { return (float)m_characterStatus.hp / kMaxHp; }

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
		bool isLockedOn = false;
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

	void ReadInput();
	bool IsMoveHeld() const { return m_inputStatus.moveDir.x * m_inputStatus.moveDir.x + m_inputStatus.moveDir.z * m_inputStatus.moveDir.z > 0.0f; }
	void MoveAlongInput(float deltaTime);
	void UpdateLockOn();
	void FaceLockTarget();
	float DistanceToLockTarget() const;

	MeshRenderer* m_meshRenderer = nullptr;
	Collider* m_collider = nullptr;
	CapsuleCollider* m_swordHitbox = nullptr;
	CapsuleCollider* m_bodyHurtbox = nullptr;
	SphereCollider* m_perfectDodgeHitbox = nullptr;
	Skeleton* m_skeleton = nullptr;
	Animator* m_animator = nullptr;
	StateMachine<State>* m_stateMachine = nullptr;
	TimelinePlaylist* m_timeline_playlist = nullptr;
	CameraComponent* m_camera = nullptr;
	float m_moveSpeed = 4.0f;
	
	// Dodge: start point and direction are fixed when the dodge begins
	DirectX::XMFLOAT3 m_dodgeStartPos{};
	DirectX::XMFLOAT3 m_dodgeDir{ 0.0f, 0.0f, 1.0f };
	float m_dodgeDistance = 3.0f;

	GameObject* m_lockTarget = nullptr;
	std::unordered_map<const GameObject*, uint32_t> m_lastHitAttackId;

	InputStatus m_inputStatus{};
	ActionStatus m_actionStatus{};
	CharacterStatus m_characterStatus{};

	const std::string m_modelPath = "Game/Assets/Model/paladin_model.model";
};