#include "Player.h"
#include "../../Engine/Core/InputManager.h"
#include "../../Game/Timeline/PlayerStrikeTimeline.h"
#include "../../Game/Timeline/PlayerIdleTimeline.h"
#include "../../Game/Timeline/PlayerRunTimeline.h"
#include "../../Game/Timeline/PlayerHurtTimeline.h"
#include "../../Game/Timeline/PlayerCounterTimeline.h"
#include "../../Game/Timeline/OneShotTimeline.h"
#include "../../Game/Timeline/PlayerDodge.h"
#include "../../Engine/Component/CameraComponent.h"
#include "../../Engine/Component/CapsuleCollider.h"
#include "../../Engine/Library/imgui/imgui.h"
#include <iterator>

Player::Player()
{
	//ORDER IS REALLY MATTER
	m_meshRenderer = AddComponent<MeshRenderer>();
	m_skeleton = AddComponent<Skeleton>();
	m_animator = AddComponent<Animator>();
	m_stateMachine = AddComponent<StateMachine<State>>();
	m_timeline_playlist = AddComponent<TimelinePlaylist>();
	m_collider = AddComponent<Collider>();
	SetName(L"Player");
}

void Player::Init(ID3D11Device* device)
{
	LoadAssets();
	transform->SetRotation(0.0f, 180.0f, 0.0f);
	GameObject::Init(device);

	SetupMaterial(device);
	SetupCollider();
	SetupAnimation();
	SetupStateMachine();
}

void Player::Update(float deltaTime)
{
	ReadInput();
	UpdateInputBuffer();
	UpdateLockOn();
	//MoveAlongInput(deltaTime);
	GameObject::Update(deltaTime);
	m_characterStatus.isHurt = false;
}

void Player::LoadAssets()
{

	if (!m_meshRenderer->Load(m_modelPath, ""))
	{
		MessageBox(nullptr, L"MeshRenderer: Model Load failed", L"Error", MB_OK);
	}
	// R07: 0 default (cloth, leather, hair), 1 skin (face, torso), 2 metal (plates) - Tools/make_material_ids.py
	m_meshRenderer->SplitIntoSlots("Game/Assets/Texture/Materials/fighter_material_id.png", 3);

	// The fighter's copies of the player clips (same names): retargeted from the paladin's clips offline,
	// barefist_moveset/retarget.py (bone lengths, rest pose and foot contact fixed per frame). The paladin's
	// originals stay in Player/ and Player/BareFist/: back to "Game/Assets/Animations/Player/" with the paladin model.
	std::string animationFolderPath = "Game/Assets/Animations/Player/Fighter/";

	std::string animpath[] = {
		animationFolderPath + "BareFist/barefist_light1_jab.anim",
		animationFolderPath + "BareFist/barefist_light2_cross.anim",
		animationFolderPath + "BareFist/barefist_light3_hook.anim",
		animationFolderPath + "BareFist/barefist_counter_prepare.anim",
		animationFolderPath + "BareFist/barefist_counter_knee.anim",
		animationFolderPath + "BareFist/barefist_heavy_leap_punch_inplace.anim", // travels in code (UpdateLeapPull)
		animationFolderPath + "run_animation.anim",
		animationFolderPath + "standing_idle_animation.anim",
		animationFolderPath + "standing_hurt_animation.anim",
		animationFolderPath + "death_animation.anim",
		animationFolderPath + "perfect_dodging_to_left_animation.anim",
		animationFolderPath + "left_run_strafe.anim",  // Mixamo, made on the fighter, in place: converted from the FBX
		animationFolderPath + "right_run_strafe.anim", // in Player/ (asset_pipeline_playground --convert-anims)
		animationFolderPath + "walking_backward.anim",
	};

	std::string animname[] = { "jab", "cross", "hook", "counter_prepare", "counter_knee", "leap", "run", "idle", "hurt", "death", "dodge_left", "strafe_left", "strafe_right", "strafe_back" };

	for (int i = 0; i < std::size(animpath); ++i)
	{
		if (!ResourceManager::GetInstance().LoadAnimation(animpath[i], animname[i], m_modelPath))
		{
			MessageBox(nullptr, L"Animation: Animation Load failed", L"Error", MB_OK);
		}
	}
}

void Player::SetupMaterial(ID3D11Device* device)
{
	const LPCWSTR vs = L"Engine/Shader/SkinnedVertexShader.hlsl";
	// slot 0: cloth, leather, hair (Default)
	Material& cloth = m_meshRenderer->GetMaterial();
	cloth.Create(device, vs, L"Engine/Shader/LitDefaultPS.hlsl");
	cloth.slotName = "cloth / leather / hair";
	// R05: Ganfaul ships a diffuse only: these two are GENERATED from it (Tools/gen_fighter_maps.py), approximate
	m_meshRenderer->LoadSurfaceMaps(device, "Game/Assets/Texture/Materials/fighter_normal.png", "Game/Assets/Texture/Materials/fighter_specular.png");
	cloth.SetSpecularIntensity(1.0f);
	cloth.roughness = 0.75f;
	cloth.roughnessShiny = 0.55f;
	cloth.rimStrength = 0.5f;
	// R07 slot 1: face + torso (Skin)
	Material& skin = m_meshRenderer->GetSlotMaterial(1);
	skin.Create(device, vs, L"Engine/Shader/LitSkinPS.hlsl");
	skin.shadingModel = Material::ShadingModel::Skin;
	skin.slotName = "skin";
	skin.skinRoughness = 0.5f;
	skin.rimStrength = 0.4f;
	// R07 slot 2: armour plates (Metal)
	Material& metal = m_meshRenderer->GetSlotMaterial(2);
	metal.Create(device, vs, L"Engine/Shader/LitMetalPS.hlsl");
	metal.shadingModel = Material::ShadingModel::Metal;
	metal.slotName = "metal";
	metal.SetSpecularIntensity(1.0f);
	metal.roughness = 0.35f;
	metal.metalDiffuse = 0.3f;
	metal.rimStrength = 0.6f;
}

void Player::SetupCollider()
{
	m_collider->SetOnProcessHitInfo(
		[this](std::vector<HitInfo> hitinfo)
		{
			if (IsDead()) return HitResult{};

			GameObject* hitBy = nullptr;

			for (auto& info : hitinfo)
			{
				if (IsAttackCollider(info.owner)) continue; // our own fists / knee

				const GameObject* other = info.collide->owner;
				IAttacker* otherAttacker = dynamic_cast<IAttacker*>(info.collide->owner);
				bool otherIsAttack = otherAttacker != nullptr && otherAttacker->IsAttackCollider(info.collide);
				if (!otherIsAttack) continue;

				uint32_t attackId = otherAttacker->GetAttackId();
				auto it = m_lastHitAttackId.find(other);
				if (it != m_lastHitAttackId.end() && it->second == attackId) continue;
				m_lastHitAttackId[other] = attackId;
				hitBy = info.collide->owner;
			}

			HitResult result{};
			if (hitBy == nullptr) return result;

			result.attacker = hitBy;
			result.victim = this;

			if (m_actionStatus.hasCounterArmor)
			{
				Debug::Log(L"Player: armor absorbed the hit\n");
				result.type = HitType::Absorbed;
				return result;
			}
			else if (m_actionStatus.inDodgeWindow)
			{
				Debug::Log(L"Player: perfect dodge!\n");
				result.type = HitType::PerfectDodge;
				return result;
			}

			result.type = HitType::Normal;
			if (m_characterStatus.hp > 0)
			{
				--m_characterStatus.hp;
				Debug::Log(L"Player : hit, HP " + std::to_wstring(m_characterStatus.hp) + L"\n");
				if (m_characterStatus.hp == 0) Debug::Log(L"Player : dead (slice 6 handles this)\n");
				m_characterStatus.isHurt = true;
			}

			return result;
		}
	);
	// fists and knee: placed every frame along the limb (PlaceStrikeBox), only on during a strike's active frames
	m_leftFistHitbox = m_collider->AddCapsuleCollider("LeftFist", DirectX::XMMatrixIdentity(), m_fistBox.radius, 0.1f,
		{ 0.0f, 1.0f, 0.0f }, {}, false);
	m_leftFistHitbox->AddOnUpdate([this](float) { PlaceStrikeBox(m_leftFistHitbox, m_fistBox, "mixamorig:LeftForeArm", "mixamorig:LeftHand"); });
	m_rightFistHitbox = m_collider->AddCapsuleCollider("RightFist", DirectX::XMMatrixIdentity(), m_fistBox.radius, 0.1f,
		{ 0.0f, 1.0f, 0.0f }, {}, false);
	m_rightFistHitbox->AddOnUpdate([this](float) { PlaceStrikeBox(m_rightFistHitbox, m_fistBox, "mixamorig:RightForeArm", "mixamorig:RightHand"); });
	m_kneeHitbox = m_collider->AddCapsuleCollider("RightKnee", DirectX::XMMatrixIdentity(), m_kneeBox.radius, 0.1f,
		{ 0.0f, 1.0f, 0.0f }, {}, false);
	m_kneeHitbox->AddOnUpdate([this](float) { PlaceStrikeBox(m_kneeHitbox, m_kneeBox, "mixamorig:RightUpLeg", "mixamorig:RightLeg"); });

	//TODO: need fix later hurtbox and hitbox should separate collider it will make it more managable.
	m_bodyHurtbox = m_collider->AddCapsuleCollider("Body", m_skeleton->GetBoneWorldTransform("mixamorig:Spine1"),
		0.3f, 0.5f,
		{ 0.0f, 1.0f, 0.0f },
		{ 0.0f, 0.0f, 0.0f }
	);
	m_bodyHurtbox->AddOnUpdate(
		[this](float deltaTime)
		{
			m_bodyHurtbox->SetCenter(m_skeleton->GetBoneWorldTransform("mixamorig:Spine1"));
		}
	);

	m_perfectDodgeHitbox = m_collider->AddSphereCollider("PerfectDodge", m_skeleton->GetBoneWorldTransform("mixamorig:Spinel"),
		1.0f,
		{ 0.0f, 1.0f, 0.0f },
		false
	);
	m_perfectDodgeHitbox->AddOnUpdate(
		[this](float deltaTime)
		{
			m_perfectDodgeHitbox->SetCenter(m_skeleton->GetBoneWorldTransform("mixamorig:Spine1"));
		}
	);
}

void Player::SetupAnimation()
{
	m_skeleton->BindMesh(m_meshRenderer->GetMeshData());
	auto cancelWindow = [this](const bool& enable) { m_actionStatus.inCancelWindow = enable; };
	// bare-fist light combo. Frames: hitbox on [start, end), cancel from cancelStart (contact: jab 14, cross 15, hook 13)
	m_timeline_playlist->AddTimeline(new PlayerStrikeTimeline(m_animator, "jab", m_leftFistHitbox, { 12, 18, 22 }, cancelWindow), "jab");
	m_timeline_playlist->AddTimeline(new PlayerStrikeTimeline(m_animator, "cross", m_rightFistHitbox, { 12, 19, 26 }, cancelWindow), "cross");
	m_timeline_playlist->AddTimeline(new PlayerStrikeTimeline(m_animator, "hook", m_leftFistHitbox, { 10, 17, 22 }, cancelWindow), "hook");
	// leap punch: right fist, contact f26 (the landing), recovers until f40
	m_timeline_playlist->AddTimeline(new PlayerStrikeTimeline(m_animator, "leap", m_rightFistHitbox, { 23, 30, 44 }, cancelWindow), "leap");
	m_timeline_playlist->AddTimeline(new PlayerIdleTimeline(m_animator), "idle");
	m_timeline_playlist->AddTimeline(new PlayerRunTimeline(m_animator), "run");

	// Locked on: a directional blend space, run forward / run-strafe right / walk back / run-strafe left.
	// Speed = how fast the clip's foot moves while it is ON the ground (fighter, measured offline); cycles = step
	// cycles in the clip (counted from the hips' bob), so they all step together: run 42 f, strafes 40 f, back 43 f;
	// phase offset (left at 0): my foot-contact measurements were too noisy to set it; tune if the feet land apart.
	// The player moves at m_moveSpeed like the unlocked run; the steps play at the rate that matches
	// (run x0.79, strafes x0.75, walk back x1.8).
	ResourceManager& rm = ResourceManager::GetInstance();
	m_strafeTrack = new BlendSpaceTrack(m_animator, [this] { return LocalMoveDir(); });
	m_strafeTrack->SetTargetSpeed(m_moveSpeed);
	m_strafeTrack->AddSample(&rm.GetAnimationData("run"), { 0.0f, 1.0f }, 5.07f, 1, 0.0f);
	m_strafeTrack->AddSample(&rm.GetAnimationData("strafe_right"), { 1.0f, 0.0f }, 5.33f, 2, 0.0f);
	m_strafeTrack->AddSample(&rm.GetAnimationData("strafe_back"), { 0.0f, -1.0f }, 5.33f, 2, 0.0f);
	m_strafeTrack->AddSample(&rm.GetAnimationData("strafe_left"), { -1.0f, 0.0f }, 5.33f, 2, 0.0f);
	Timeline* strafe = new Timeline(1 << 24); // a loop with no clip length of its own: the track keeps the phase
	strafe->isLooping = true;
	strafe->AddTrack(m_strafeTrack);
	m_timeline_playlist->AddTimeline(strafe, "strafe");
	m_timeline_playlist->AddTimeline(new PlayerDodge(m_animator, m_bodyHurtbox, m_perfectDodgeHitbox, [this](const bool& enable)
		{
			m_actionStatus.inCancelWindow = enable;
		}
		, [this](const bool& enable)
		{
			m_actionStatus.inDodgeWindow = enable;
		}
		, [this](float t)
		{
			// ease out: fast off the start, slows into the stop. Moves by the change since last frame (not from
			// the start point), so the pushbox can stop a dodge at the enemy instead of it passing through.
			float eased = 1.0f - (1.0f - t) * (1.0f - t);
			float step = (eased - m_dodgeEased) * m_dodgeDistance;
			m_dodgeEased = eased;
			DirectX::XMFLOAT3 pos = transform->GetPosition();
			pos.x += m_dodgeDir.x * step;
			pos.z += m_dodgeDir.z * step;
			transform->SetPosition(pos);
		}
		, [] {})
		, "dodge_left"
	);
	m_timeline_playlist->AddTimeline(new OneShotTimeline(m_animator, "death"), "death");
	m_timeline_playlist->AddTimeline(new PlayerHurtTimeline(m_animator), "hurt");
	m_timeline_playlist->AddTimeline(new PlayerCounterTimeline(m_animator, m_kneeHitbox,
		[this](const bool& armor)
		{
			m_actionStatus.hasCounterArmor = armor;
		}
	), "counter");
}

void Player::SetupStateMachine()
{
	StateNode<State> neutral(L"Neutral");
	neutral.SetOnEnter(
		[this]() {
			m_timeline_playlist->Play("idle");
		}
	);
	neutral.SetOnUpdate(
		[this](float deltaTime)
		{
			TurnTowardLockTarget(deltaTime, m_turnSpeed);
		}
	);

	//Transition Order Matter here.
	neutral.AddTransition(State::Countering, [this] { return IsBuffered(BufferedAction::Counter);	});
	neutral.AddTransition(State::Attacking, [this] {	return IsBuffered(BufferedAction::Attack);	});
	neutral.AddTransition(State::Dodging, [this] { return IsBuffered(BufferedAction::Dodge); });
	neutral.AddTransition(State::Moving, [this] { return IsMoveHeld(); });

	StateNode<State> moving(L"Moving");
	moving.SetOnEnter([this] { m_timeline_playlist->Play(UseStrafe() ? "strafe" : "run"); });
	moving.SetOnUpdate([this](float deltaTime)
		{
			// lock on / off while moving: switch (Play does nothing if it's already that one; the change blends)
			m_timeline_playlist->Play(UseStrafe() ? "strafe" : "run");
			MoveAlongInput(deltaTime);
		});
	moving.AddTransition(State::Countering, [this] { return IsBuffered(BufferedAction::Counter); });
	moving.AddTransition(State::Attacking, [this] { return IsBuffered(BufferedAction::Attack); });
	moving.AddTransition(State::Dodging, [this] { return IsBuffered(BufferedAction::Dodge); });
	moving.AddTransition(State::Neutral, [this] { return !IsMoveHeld(); });

	StateNode<State> attacking(L"Attacking");
	attacking.SetOnEnter([this]
		{
			ConsumeBuffer();
			++m_actionStatus.attackId;
			// (no snap: the wind-up turns him toward the target, see onUpdate)
			// chained from the previous hit's cancel window = the next hit of jab > cross > hook, otherwise the jab
			bool chained = m_stateMachine->GetPreviousState() == State::Attacking;
			m_isLeaping = !chained && WantsLeap();
			if (m_isLeaping)
			{
				// target far off: leap at it. The combo carries on from here with the jab.
				m_comboStep = -1;
				m_leapEased = 0.0f;
				m_strikeStepFramesLeft = 0;
				m_timeline_playlist->Play("leap", true);
				return;
			}
			m_comboStep = chained ? (m_comboStep + 1) % 3 : 0;
			static const char* kCombo[] = { "jab", "cross", "hook" };
			m_timeline_playlist->Play(kCombo[m_comboStep], true);
			StartStrikeStep();
		}
	);
	attacking.SetOnUpdate([this](float deltaTime)
		{
			TurnTowardLockTarget(deltaTime, m_actionTurnSpeed);
			if (m_isLeaping) UpdateLeapPull();
			else UpdateStrikeStep();
		}
	);
	attacking.AddTransition(State::Dodging, [this] { return IsBuffered(BufferedAction::Dodge) && m_actionStatus.inCancelWindow; });
	attacking.AddTransition(State::Countering, [this] { return IsBuffered(BufferedAction::Counter) && m_actionStatus.inCancelWindow; });
	attacking.AddTransition(State::Attacking, [this] { return IsBuffered(BufferedAction::Attack) && m_actionStatus.inCancelWindow; });
	attacking.AddTransition(State::Moving, [this] { return IsMoveHeld() && m_actionStatus.inCancelWindow; });
	attacking.AddTransition(State::Neutral, [this] { return m_timeline_playlist->IsCurrentFinished(); });

	StateNode<State> countering(L"Countering");
	countering.SetOnEnter([this]
		{
			ConsumeBuffer();
			++m_actionStatus.attackId;
			m_timeline_playlist->Play("counter");
		}
	);
	countering.SetOnUpdate([this](float deltaTime) { TurnTowardLockTarget(deltaTime, m_actionTurnSpeed); });
	countering.AddTransition(State::Neutral, [this] {return m_timeline_playlist->IsCurrentFinished(); });

	StateNode<State> dodging(L"Dodging");
	dodging.SetOnEnter([this]
		{
			ConsumeBuffer();
			m_dodgeEased = 0.0f;
			// the stick, already camera-relative (ReadInput): the dodge goes where the stick points on SCREEN
			m_dodgeDir = IsMoveHeld() ? m_inputStatus.moveDir : NeutralDodgeDirection();
			if (m_dodgeFacesClip)
			{
				// the character's left for yaw y is (cos y, 0, -sin y) (rot.y = 0 faces +Z): solve for y
				DirectX::XMFLOAT3 rot = transform->GetRotation();
				rot.y = DirectX::XMConvertToDegrees(atan2f(-m_dodgeDir.z, m_dodgeDir.x));
				transform->SetRotation(rot);
			}
			// true: a dodge chained from the cancel window starts the timeline over
			m_timeline_playlist->Play("dodge_left", true);
		}
	);
	dodging.SetOnUpdate([this](float deltaTime)
		{
			if (!m_dodgeFacesClip) TurnTowardLockTarget(deltaTime, m_turnSpeed); // facing the clip: hold it, turn back after
		}
	);
	dodging.AddTransition(State::Dodging, [this] { return IsBuffered(BufferedAction::Dodge) && m_actionStatus.inCancelWindow; });
	dodging.AddTransition(State::Countering, [this] { return IsBuffered(BufferedAction::Counter) && m_actionStatus.inCancelWindow; });
	dodging.AddTransition(State::Attacking, [this] { return IsBuffered(BufferedAction::Attack) && m_actionStatus.inCancelWindow; });
	dodging.AddTransition(State::Moving, [this] { return IsMoveHeld() && m_actionStatus.inCancelWindow; });
	dodging.AddTransition(State::Neutral, [this] { return m_timeline_playlist->IsCurrentFinished(); });

	StateNode<State> hurt(L"Hurt");
	hurt.SetOnEnter([this] { ConsumeBuffer(); m_timeline_playlist->Play("hurt"); });
	hurt.AddTransition(State::Neutral, [this] { return m_timeline_playlist->IsCurrentFinished(); });

	StateNode<State> dead(L"Dead");
	dead.SetOnEnter([this] {m_timeline_playlist->Play("death"); });

	m_stateMachine->AddState(State::Neutral, neutral);
	m_stateMachine->AddState(State::Moving, moving);
	m_stateMachine->AddState(State::Attacking, attacking);
	m_stateMachine->AddState(State::Countering, countering);
	m_stateMachine->AddState(State::Dodging, dodging);
	m_stateMachine->AddState(State::Hurt, hurt);
	m_stateMachine->AddState(State::Dead, dead);

	// Any State. Counter armor is handled in the hit processor (isHurt will never set while armored)
	m_stateMachine->AddAnyTransition(State::Dead, [this] { return IsDead(); });
	m_stateMachine->AddAnyTransition(State::Hurt, [this] { return m_characterStatus.isHurt; });
	m_stateMachine->Start(State::Neutral);
}

void Player::ReadInput()
{
	if (m_scripted)
	{
		m_inputStatus = InputStatus{};
		m_inputStatus.moveDir = m_scriptedMove;
		return;
	}
	InputManager& input = InputManager::Get();

	float yawDeg = m_camera != nullptr ? m_camera->m_yaw : transform->GetRotation().y;
	float camYawRad = DirectX::XMConvertToRadians(yawDeg);
	DirectX::XMFLOAT3 camForward{ sinf(camYawRad), 0.0f, cosf(camYawRad) };
	DirectX::XMFLOAT3 camRight{ -cosf(camYawRad), 0.0f, sinf(camYawRad) }; // cross(forward, up) in this right-handed, Y-up system

	DirectX::XMFLOAT3 dir{ 0.0f, 0.0f, 0.0f };
	if (input.IsKeyDown('W')) { dir.x += camForward.x; dir.z += camForward.z; }
	if (input.IsKeyDown('S')) { dir.x -= camForward.x; dir.z -= camForward.z; }
	if (input.IsKeyDown('D')) { dir.x += camRight.x;   dir.z += camRight.z; }
	if (input.IsKeyDown('A')) { dir.x -= camRight.x;   dir.z -= camRight.z; }

	// pad: left stick moves, camera-relative like WASD (up = camera forward)
	const Gamepad& pad = input.GetPad();
	DirectX::XMFLOAT2 stick = pad.GetLeftStick();
	dir.x += camForward.x * stick.y + camRight.x * stick.x;
	dir.z += camForward.z * stick.y + camRight.z * stick.x;

	float lenSq = dir.x * dir.x + dir.z * dir.z;
	if (lenSq > 1e-6f)
	{
		float invLen = 1.0f / sqrtf(lenSq);
		dir.x *= invLen;
		dir.z *= invLen;
	}
	else
	{
		dir = { 0.0f, 0.0f, 0.0f };
	}
	m_inputStatus.moveDir = dir;

	// pad: R1 attack, X dodge, O counter, R3 lock-on
	m_inputStatus.attackPressed = input.IsKeyPressed('J') || input.IsMousePressed(InputManager::MOUSE_LEFT) || pad.IsPressed(PadButton::R1);
	m_inputStatus.lockOnPressed = input.IsKeyPressed('F') || pad.IsPressed(PadButton::R3);
	m_inputStatus.counterPressed = input.IsKeyPressed('L') || pad.IsPressed(PadButton::Circle);
	m_inputStatus.dodgePressed = input.IsKeyPressed(VK_SPACE) || pad.IsPressed(PadButton::Cross);

	if (input.IsKeyPressed('K') && m_lockTarget != nullptr)
	{
		Debug::Log(L"Debug: player-enemy distance = " + std::to_wstring(DistanceToLockTarget()) + L"\n");
	}

}

// The newest action press fills the buffer (replacing an older one); otherwise it counts down.
// It does not count down during hit stop: a press made while the hit freezes the timeline is still there after it.
void Player::UpdateInputBuffer()
{
	BufferedAction pressed = BufferedAction::None;
	// two on the same frame: counter > attack > dodge, the same order as Neutral's transitions
	if (m_inputStatus.dodgePressed) pressed = BufferedAction::Dodge;
	if (m_inputStatus.attackPressed) pressed = BufferedAction::Attack;
	if (m_inputStatus.counterPressed) pressed = BufferedAction::Counter;

	if (pressed != BufferedAction::None)
	{
		m_inputBuffer.action = pressed;
		m_inputBuffer.framesLeft = m_bufferFrames;
		return;
	}
	if (m_inputBuffer.framesLeft > 0 && !m_timeline_playlist->IsFrozen())
	{
		--m_inputBuffer.framesLeft;
		if (m_inputBuffer.framesLeft == 0) m_inputBuffer.action = BufferedAction::None;
	}
}

void Player::MoveAlongInput(float deltaTime)
{
	if (!IsMoveHeld()) return;

	// locked on: the blend space plays its steps at the rate that matches m_moveSpeed
	if (m_strafeTrack != nullptr) m_strafeTrack->SetTargetSpeed(m_moveSpeed);
	float speed = m_moveSpeed * deltaTime;
	DirectX::XMFLOAT3 pos = transform->GetPosition();

	pos.x += m_inputStatus.moveDir.x * speed;
	pos.z += m_inputStatus.moveDir.z * speed;

	transform->SetPosition(pos);

	// Face where he moves (rot.y = 0 faces local +Z), or the target while locked on: turned toward, not snapped
	if (m_characterStatus.isLockedOn && m_lockTarget != nullptr) TurnTowardLockTarget(deltaTime, m_turnSpeed);
	else TurnToward(DirectX::XMConvertToDegrees(atan2f(m_inputStatus.moveDir.x, m_inputStatus.moveDir.z)), deltaTime, m_turnSpeed);
}

void Player::UpdateLockOn()
{
	if (m_inputStatus.lockOnPressed && m_lockTarget != nullptr)
	{
		m_characterStatus.isLockedOn = !m_characterStatus.isLockedOn;
	}
}

void Player::FaceLockTarget()
{
	if (!m_characterStatus.isLockedOn || m_lockTarget == nullptr)
	{
		return;
	}

	DirectX::XMFLOAT3 pos = transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = m_lockTarget->transform->GetPosition();
	DirectX::XMFLOAT3 rot = transform->GetRotation();
	rot.y = DirectX::XMConvertToDegrees(atan2(targetPos.x - pos.x, targetPos.z - pos.z));
	transform->SetRotation(rot);
}

// Slerp the yaw toward a target yaw: both as rotations about Y, quaternion slerp takes the short way round.
// t = 1 - e^(-speed * dt): the same turn over time at any frame rate, fast at first, easing into the target.
void Player::TurnToward(float targetYawDeg, float deltaTime, float speed)
{
	using namespace DirectX;
	XMFLOAT3 rot = transform->GetRotation();
	float t = 1.0f - expf(-speed * deltaTime);
	XMVECTOR from = XMQuaternionRotationRollPitchYaw(0.0f, XMConvertToRadians(rot.y), 0.0f);
	XMVECTOR to = XMQuaternionRotationRollPitchYaw(0.0f, XMConvertToRadians(targetYawDeg), 0.0f);
	XMFLOAT4 q;
	XMStoreFloat4(&q, XMQuaternionSlerp(from, to, t));
	// yaw back out of a rotation about Y: q = (0, sin(y/2), 0, cos(y/2))
	rot.y = XMConvertToDegrees(2.0f * atan2f(q.y, q.w));
	transform->SetRotation(rot);
}

DirectX::XMFLOAT3 Player::NeutralDodgeDirection() const
{
	DirectX::XMFLOAT3 pos = transform->GetPosition();
	float yawRad = DirectX::XMConvertToRadians(transform->GetRotation().y);
	if (!m_neutralBackstep) return { cosf(yawRad), 0.0f, -sinf(yawRad) }; // the old hop to the left
	// backstep: away from the target if there is one, else away from where the body faces
	DirectX::XMFLOAT3 away{ -sinf(yawRad), 0.0f, -cosf(yawRad) };
	if (m_lockTarget != nullptr)
	{
		DirectX::XMFLOAT3 t = m_lockTarget->transform->GetPosition();
		float dx = pos.x - t.x, dz = pos.z - t.z, len = sqrtf(dx * dx + dz * dz);
		if (len > 1e-3f) away = { dx / len, 0.0f, dz / len };
	}
	return away;
}

void Player::TurnTowardLockTarget(float deltaTime, float speed)
{
	if (!m_characterStatus.isLockedOn || m_lockTarget == nullptr) return;
	DirectX::XMFLOAT3 pos = transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = m_lockTarget->transform->GetPosition();
	TurnToward(DirectX::XMConvertToDegrees(atan2f(targetPos.x - pos.x, targetPos.z - pos.z)), deltaTime, speed);
}

// Attack step-in (light motion warping): during a strike's startup, slide toward / away from the target so the
// fist arrives at m_strikeRange. Hit pushback moves the enemy away every hit; this is what lets the next hit
// of the combo still reach. Only when locked on or the target is in front, and only if the gap is small
// (m_strikeAssistMax): a far target is a whiff, not a teleport.
void Player::StartStrikeStep()
{
	static const int kActiveStart[] = { 12, 12, 10 }; // jab, cross, hook: same as the hitbox windows in SetupAnimation
	m_strikeStepFramesLeft = 0;
	if (m_lockTarget == nullptr) return;

	DirectX::XMFLOAT3 pos = transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = m_lockTarget->transform->GetPosition();
	float dx = targetPos.x - pos.x;
	float dz = targetPos.z - pos.z;
	float distance = sqrtf(dx * dx + dz * dz);
	if (distance < FLT_EPSILON) return;

	float yawRad = DirectX::XMConvertToRadians(transform->GetRotation().y);
	float facingDot = (sinf(yawRad) * dx + cosf(yawRad) * dz) / distance;
	bool aimed = m_characterStatus.isLockedOn || facingDot > 0.7f; // ~45 degrees either side
	if (!aimed || fabsf(distance - m_strikeRange) > m_strikeAssistMax) return;

	m_strikeStepFramesLeft = kActiveStart[m_comboStep];
}

void Player::UpdateStrikeStep()
{
	if (m_strikeStepFramesLeft <= 0 || m_lockTarget == nullptr) return;

	DirectX::XMFLOAT3 pos = transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = m_lockTarget->transform->GetPosition();
	float dx = targetPos.x - pos.x;
	float dz = targetPos.z - pos.z;
	float distance = sqrtf(dx * dx + dz * dz);
	if (distance < FLT_EPSILON) { m_strikeStepFramesLeft = 0; return; }

	// spread what is left of the gap over the frames left, so it lands exactly at the first active frame
	float step = (distance - m_strikeRange) / m_strikeStepFramesLeft;
	--m_strikeStepFramesLeft;
	pos.x += dx / distance * step;
	pos.z += dz / distance * step;
	transform->SetPosition(pos);
}

// Leap: an opener (not chained) at a target the jab's step-in can't reach, but within m_leapRangeMax.
// Same aim rule as the step-in: locked on, or the target within ~45 degrees of where he faces.
bool Player::WantsLeap() const
{
	if (m_lockTarget == nullptr) return false;
	DirectX::XMFLOAT3 pos = transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = m_lockTarget->transform->GetPosition();
	float dx = targetPos.x - pos.x;
	float dz = targetPos.z - pos.z;
	float distance = sqrtf(dx * dx + dz * dz);
	if (distance < FLT_EPSILON) return false;

	float yawRad = DirectX::XMConvertToRadians(transform->GetRotation().y);
	float facingDot = (sinf(yawRad) * dx + cosf(yawRad) * dz) / distance;
	bool aimed = m_characterStatus.isLockedOn || facingDot > 0.7f;
	return aimed && distance > m_strikeRange + m_strikeAssistMax && distance <= m_leapRangeMax;
}

// The pull (motion warping on the in-place clip): the clip's flight is f10-26 on a smoothstep (as its root travel
// was authored, barefist_moveset/moves.py leap_punch). Each frame he covers the share of what is LEFT of the gap
// that the curve covers this frame, re-measured every frame, so he lands exactly at m_strikeRange on f26 even if the
// target moves. Never pulls him backward (a target that came closer is the pushbox's job).
void Player::UpdateLeapPull()
{
	if (m_lockTarget == nullptr) return;
	const float kFlightStart = 10.0f, kFlightEnd = 26.0f;
	float frame = m_timeline_playlist->CurrentFrame();
	float t = std::clamp((frame - kFlightStart) / (kFlightEnd - kFlightStart), 0.0f, 1.0f);
	float eased = t * t * (3.0f - 2.0f * t);
	if (eased <= m_leapEased) return; // windup, hit stop, or already landed
	float share = m_leapEased >= 1.0f ? 1.0f : (eased - m_leapEased) / (1.0f - m_leapEased);
	m_leapEased = eased;

	DirectX::XMFLOAT3 pos = transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = m_lockTarget->transform->GetPosition();
	float dx = targetPos.x - pos.x;
	float dz = targetPos.z - pos.z;
	float distance = sqrtf(dx * dx + dz * dz);
	if (distance < FLT_EPSILON) return;
	float step = (std::max)(0.0f, distance - m_strikeRange) * share;
	pos.x += dx / distance * step;
	pos.z += dz / distance * step;
	transform->SetPosition(pos);
}

// The move input seen from the player: x = to its right, y = forward (rot.y = 0 faces +Z; right = (-cos, 0, sin)
// as in ReadInput). Read after FaceLockTarget turned the player, so it's relative to facing the target.
DirectX::XMFLOAT2 Player::LocalMoveDir() const
{
	float yawRad = DirectX::XMConvertToRadians(transform->GetRotation().y);
	const DirectX::XMFLOAT3& d = m_inputStatus.moveDir;
	float right = d.x * -cosf(yawRad) + d.z * sinf(yawRad);
	float forward = d.x * sinf(yawRad) + d.z * cosf(yawRad);
	return { right, forward };
}

float Player::DistanceToLockTarget() const
{
	if (m_lockTarget == nullptr) return 0.0f;
	DirectX::XMFLOAT3 pos = transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = m_lockTarget->transform->GetPosition();
	float dx = targetPos.x - pos.x;
	float dz = targetPos.z - pos.z;
	return sqrtf(dx * dx + dz * dz);
}

void Player::PlaceStrikeBox(CapsuleCollider* box, const StrikeBox& size, const char* fromBone, const char* jointBone)
{
	using namespace DirectX;
	XMVECTOR from = m_skeleton->GetBoneWorldTransform(fromBone).r[3];
	XMVECTOR joint = m_skeleton->GetBoneWorldTransform(jointBone).r[3];
	XMVECTOR dir = XMVectorSubtract(joint, from);
	if (XMVectorGetX(XMVector3LengthSq(dir)) < 1e-8f) dir = XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f);
	dir = XMVector3Normalize(dir);

	// an unscaled frame whose Y axis points along the limb: the capsule axis (local Y) and the offset are in world units
	XMVECTOR helper = fabsf(XMVectorGetY(dir)) > 0.9f ? XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f) : XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
	XMVECTOR side = XMVector3Normalize(XMVector3Cross(helper, dir));
	XMVECTOR third = XMVector3Cross(side, dir);
	XMMATRIX frame(side, dir, third, XMVectorSetW(joint, 1.0f));

	box->SetRadius(size.radius);
	box->SetHalfHeight((size.reach - size.back) * 0.5f);
	box->SetCenterOffset({ 0.0f, (size.reach + size.back) * 0.5f, 0.0f });
	box->SetCenter(frame);
}

void Player::DrawTuningUI()
{
	ImGui::SeparatorText("Fist hitbox (jab, cross, hook)");
	ImGui::SliderFloat("Fist reach", &m_fistBox.reach, 0.0f, 0.8f);   // past the wrist; the knuckles are ~0.1
	ImGui::SliderFloat("Fist start", &m_fistBox.back, -0.3f, 0.3f);
	ImGui::SliderFloat("Fist radius", &m_fistBox.radius, 0.02f, 0.5f);
	ImGui::SeparatorText("Turning (slerp)");
	ImGui::SliderFloat("Turn speed", &m_turnSpeed, 1.0f, 40.0f);          // move / idle / dodge
	ImGui::Checkbox("Dodge: body faces the clip", &m_dodgeFacesClip);
	ImGui::SameLine();
	ImGui::Checkbox("No stick = backstep", &m_neutralBackstep);
	ImGui::SliderFloat("Action turn speed", &m_actionTurnSpeed, 1.0f, 60.0f); // attack / counter wind-up
	if (m_strafeTrack != nullptr) ImGui::SliderFloat("Strafe direction smoothing", &m_strafeTrack->DirectionSmoothing(), 0.0f, 30.0f); // 0 = jumps with the input
	ImGui::SeparatorText("Animation");
	ImGui::SliderFloat("Blend between timelines (f)", &m_timeline_playlist->BlendFrames(), 0.0f, 20.0f, "%.0f"); // 0 = snap
	ImGui::SeparatorText("Input buffer");
	ImGui::SliderInt("Buffer frames", &m_bufferFrames, 1, 30); // how early a press may come and still happen
	static const char* kBufferedNames[] = { "-", "attack", "dodge", "counter" };
	ImGui::Text("Buffered: %s (%d f left)", kBufferedNames[(int)m_inputBuffer.action], m_inputBuffer.framesLeft);
	ImGui::SeparatorText("Attack step-in (combo follows the pushback)");
	ImGui::SliderFloat("Strike range", &m_strikeRange, 0.5f, 3.0f);        // centre to centre when the fist lands
	ImGui::SliderFloat("Step-in max", &m_strikeAssistMax, 0.0f, 2.0f);     // farther off than this = no step, a whiff
	ImGui::SeparatorText("Leap punch (opener from far away)");
	ImGui::SliderFloat("Leap range max", &m_leapRangeMax, 3.0f, 10.0f);     // from strike range + step-in max to this
	ImGui::Text("Leaps from %.2f to %.2f m", m_strikeRange + m_strikeAssistMax, m_leapRangeMax);
	ImGui::SeparatorText("Knee hitbox (counter)");
	ImGui::SliderFloat("Knee reach", &m_kneeBox.reach, 0.0f, 0.8f);
	ImGui::SliderFloat("Knee start", &m_kneeBox.back, -0.3f, 0.3f);
	ImGui::SliderFloat("Knee radius", &m_kneeBox.radius, 0.02f, 0.5f);
	if (ImGui::Button("Copy hitbox values"))
	{
		char buf[256];
		snprintf(buf, sizeof(buf), "m_fistBox{ %.3ff, %.3ff, %.3ff };\nm_kneeBox{ %.3ff, %.3ff, %.3ff };",
			m_fistBox.reach, m_fistBox.back, m_fistBox.radius, m_kneeBox.reach, m_kneeBox.back, m_kneeBox.radius);
		ImGui::SetClipboardText(buf);
	}
}
