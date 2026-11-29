#include "Enemy.h"
#include "../../Engine/Core/MaterialFile.h"
#include "../../Engine/Core/ResourceManager.h"
#include "../Timeline/EnemyIdleTimeline.h"
#include "../Timeline/EnemyHurtTimeline.h"
#include "../Timeline/EnemyCounterHurtTimeline.h"
#include "../Timeline/OneShotTimeline.h"
#include "../Timeline/EnemyAttackFiles.h"
#include "IAttacker.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../../Engine/Core/ParticleSystem.h"
#include "../../Engine/Core/GameTime.h"
#include "../Scene/StatusResolver.h"
#include "HitMotion.h"
#include "StageMover.h"
#include <algorithm>
#include <iterator>

namespace
{
	// after a roar: timeline names for the Attacking state; same order as the "Next attack" list in DrawTuningUI (after "cycle")
	const char* kAttackNames[] = { "attack", "attack_pattern1", "attack_pattern2", "attack_pattern3" };
	constexpr int kAttackCount = (int)std::size(kAttackNames);
	// after a run-in: one of these, picked at random each time (basic = hook L + R, the fastest; pattern 1 = punch,
	// hook, thrust). Basic is never in the roar cycle.
	const char* kRunInAttacks[] = { "attack_basic", "attack_pattern1" };
	constexpr int kRunInAttackCount = (int)std::size(kRunInAttacks);

	std::wstring Fixed2(float x) { wchar_t b[32]; swprintf_s(b, L"%.2f", x); return b; } // the reaction log lines
}

Enemy::Enemy()
{
	m_mesh = AddComponent<MeshRenderer>();
	m_collider = AddComponent<Collider>();
	m_skeleton = AddComponent<Skeleton>();
	m_animator = AddComponent<Animator>();
	m_stateMachine = AddComponent<StateMachine<State>>();
	m_timeline_playlist = AddComponent<TimelinePlaylist>();
	AddComponent<HitMotion>(); // the Director's pushback / knockback verbs move it through this
	AddComponent<StageMover>(); // its steps meet the arena (S9a); DemoScene gives it the stage
	SetName(L"Enemy");
	// S2a: an attribute set, written only by the Status resolver (Q-06)
	m_attributes.Declare({ "hp", "HP", (float)kMaxHp, 0.0f, (float)kMaxHp });
	m_attributes.Declare({ "stagger", "Stagger", 0.0f, 0.0f, (float)kStaggerMax });
	m_attributes.Declare({ "staggerMax", "Stagger gauge", (float)kStaggerMax, 1.0f, (float)kStaggerMax });
	m_hpSlot = m_attributes.Find("hp");
	m_staggerSlot = m_attributes.Find("stagger");
	m_staggerMaxSlot = m_attributes.Find("staggerMax");
}

void Enemy::Init(ID3D11Device* device)
{
	LoadAssets();
	HitReaction::Load(HitReaction::kPath, m_reactions);
	EnemyAttackTest::Load(EnemyAttackTest::kPath, m_test);
	transform->SetRotation(0.0f, 180.0f, 0.0f);
	transform->SetPosition(3.0f, 0.0f, 5.0f);
	GameObject::Init(device);

	SetupMaterial(device);
	SetupCollider();
	SetupAnimation();
	SetupStateMachine();
}

void Enemy::Update(float deltaTime)
{
	ReadVerdicts(); // before its state machine: last tick's verdict is acted on this tick, as the old hit flags were
	// held for a Fury: its states get no time (no strafe, no run-in, no cooldown), so it stands where it is
	GameObject::Update(m_furyHold ? 0.0f : deltaTime);
	if (m_furyHold)
	{
		// a hit stop on it (each Fury strike) replaces the freeze with a short one: freeze it again
		if (!m_timeline_playlist->IsFrozen()) m_timeline_playlist->Freeze(kFuryHoldFreezeFrames);
		m_handHitbox->SetEnable(false);
		m_rightHandHitbox->SetEnable(false);
		m_slamHitbox->SetEnable(false);
	}
	if (m_counterHold)
	{
		// the frozen timeline still writes its frame's hitbox state: keep the attack boxes off while held
		m_handHitbox->SetEnable(false);
		m_rightHandHitbox->SetEnable(false);
		m_slamHitbox->SetEnable(false);
		if (++m_counterHoldFrames >= kCounterHoldMaxFrames) ReleaseCounterHold();
	}
	UpdateAttackIds();          // after the timeline switched the hitboxes this frame, before DemoScene checks the hits
	UpdateCounterBox();         // same timing: on / off for this frame's state, before the hit checks
	UpdateHeadTwist(deltaTime); // after the timeline ran this frame (it sets m_trackedThisFrame); the pose uses it next frame
	UpdateFlinch(deltaTime);
	m_characterStatus.isHurt = false;
	WatchAttackFiles();
}

void Enemy::DrawTuningUI()
{
	ImGui::SliderFloat("Blend between timelines (f)", &m_timeline_playlist->BlendFrames(), 0.0f, 20.0f, "%.0f"); // 0 = snap
	ImGui::SliderFloat("Strike yaw offset", &m_strikeYawOffset, -90.0f, 90.0f);
	ImGui::SliderFloat("Head twist share", &m_headTwistShare, -1.5f, 1.5f); // 1 = face fully on target; flip sign if it turns the wrong way
	ImGui::SliderFloat("Head return deg/s", &m_headReturnDegPerSec, 30.0f, 1000.0f);
	ImGui::SliderFloat3("Neck twist axis", &m_headTwistAxis.x, -1.0f, 1.0f);
	ImGui::SliderFloat("Track deg/frame", &m_trackDegPerFrame, 0.0f, 20.0f);
	ImGui::SliderFloat("Attack range", &m_attackRange, 1.0f, 10.0f);
	ImGui::SeparatorText("Attacks");
	const char* attackItems[] = { "cycle", "swipe", "pattern 1 (punch, hook, thrust)", "pattern 2 (punch, hook, swipe)", "pattern 3 (sequence + slam)" }; // after a roar; a run-in picks basic or pattern 1 at random
	int forced = m_forcedAttack + 1; // list index 0 = cycle
	if (ImGui::Combo("Next attack", &forced, attackItems, IM_ARRAYSIZE(attackItems))) m_forcedAttack = forced - 1;
	if (ImGui::SliderFloat("Slam radius", &m_slamRadius, 0.2f, 3.0f)) m_slamHitbox->SetRadius(m_slamRadius);
	ImGui::SliderInt("Slam ring points", &m_slamRingPoints, 4, 48);
	if (ImGui::Button("Test slam ring"))
	{
		// under the slam box where it is now (its reach is the slam's tracking window in attack_pattern3.timeline)
		EmitSlamRing(m_slamHitbox->GetCenterPosition());
	}

	ImGui::SeparatorText("Between attacks");
	ImGui::SliderFloat("Attack cooldown (strafe s)", &m_attackCooldownTime, 0.0f, 5.0f);
	ImGui::SliderFloat("Run speed", &m_runSpeed, 0.5f, 12.0f);
	ImGui::SliderFloat("Run-in distance", &m_runInDistance, 0.5f, 5.0f);
	ImGui::SliderFloat("Strafe speed", &m_strafeSpeed, 0.0f, 5.0f);
	ImGui::Checkbox("Flip strafe direction", &m_flipStrafe);

	ImGui::SeparatorText("Counter box (only counter moves hit it, on while attacking)");
	ImGui::SliderFloat("Counter box radius", &m_counterBoxRadius, 0.5f, 3.0f);
	ImGui::SliderFloat("Counter box half height", &m_counterBoxHalfHeight, 0.0f, 2.0f);
	ImGui::Text("Counter box: %s", m_counterBox != nullptr && m_counterBox->IsEnabled() ? "on" : "off");
	ImGui::SeparatorText("Stagger");
	// read-only: the gauge is an attribute, and only the Status resolver writes attributes (Q-06)
	ImGui::Text("Points %.0f / %.0f", m_attributes.Value(m_staggerSlot), m_attributes.Value(m_staggerMaxSlot));
	ImGui::SliderFloat("Flinch seconds", &m_flinchSeconds, 0.05f, 1.0f);
	// the reaction file's numbers, live (the next hit uses them; the file stays as it is)
	ImGui::SliderFloat("Side blow swing deg", &m_reactions.sideSwingDegrees, 0.0f, 90.0f);
	for (int d = 0; d < (int)HitReaction::From::Count; ++d)
	{
		const std::string label = std::string("Lean deg, hit from ") + HitReaction::FromName((HitReaction::From)d) + " (flinch / hurt / countered)";
		ImGui::SliderFloat3(label.c_str(), m_reactions.leanDegrees[d], 0.0f, 90.0f);
	}
	if (ImGui::Button("Test flinch")) StartFlinch();

	if (ImGui::TreeNode("Hurtboxes"))
	{
		for (size_t i = 0; i < m_hurtboxDefs.size() && i < m_hurtboxes.size(); ++i)
		{
			HurtboxDef& def = m_hurtboxDefs[i];
			ImGui::PushID((int)i);
			if (ImGui::TreeNode(def.bone.c_str()))
			{
				bool changed = false;
				changed |= ImGui::SliderFloat("Radius", &def.radius, 0.05f, 2.0f);
				changed |= ImGui::SliderFloat("Half height", &def.halfHeight, 0.0f, 2.0f);
				changed |= ImGui::SliderFloat3("Offset (bone local)", &def.offset.x, -100.0f, 100.0f);
				changed |= ImGui::SliderFloat3("Axis (bone local)", &def.axis.x, -1.0f, 1.0f);
				if (changed)
				{
					m_hurtboxes[i]->SetRadius(def.radius);
					m_hurtboxes[i]->SetHalfHeight(def.halfHeight);
					m_hurtboxes[i]->SetCenterOffset(def.offset);
					m_hurtboxes[i]->SetLocalAxis(def.axis);
				}
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
		// Copies the table in C++ form to the clipboard, ready to paste back into SetupCollider()
		if (ImGui::Button("Copy hurtbox values"))
		{
			std::string table;
			for (const HurtboxDef& def : m_hurtboxDefs)
			{
				char line[256];
				sprintf_s(line, "\t\t{ \"%s\", %.2ff, %.2ff, { %.2ff, %.2ff, %.2ff }, { %.1ff, %.1ff, %.1ff } },\n",
					def.bone.c_str(), def.radius, def.halfHeight, def.axis.x, def.axis.y, def.axis.z, def.offset.x, def.offset.y, def.offset.z);
				table += line;
			}
			ImGui::SetClipboardText(table.c_str());
		}
		ImGui::TreePop();
	}
}

void Enemy::LoadAssets()
{
	const std::string modelPath = EnemyAttackFiles::kModelFile;
	if (!m_mesh->Load(modelPath, ""))
	{
		MessageBox(nullptr, L"MeshRenderer: Model Load failed", L"Error", MB_OK);
	}
	// R09: the material file names the maps + the material ID map (0 leather/horn/teeth, 1 hide, 2 spikes)
	m_materials = &ResourceManager::GetInstance().GetMaterialSet(m_materialPath);
	if (!m_materials->file.materialIdMap.empty())
		m_mesh->SplitIntoSlots(m_materials->file.materialIdMap, m_materials->file.SlotCount());

	// the clip table is shared with the editor, which checks the attack files' clip names and ranges against it
	for (const EnemyAttackFiles::ClipFile& clip : EnemyAttackFiles::kClips)
	{
		if (!ResourceManager::GetInstance().LoadAnimation(clip.path, clip.name, modelPath))
		{
			MessageBox(nullptr, L"Animation: Animation Load failed", L"Error", MB_OK);
		}
	}
}

void Enemy::SetupMaterial(ID3D11Device* device)
{
	// R09: every slot's shading model and parameters come from the material file (Game/Assets/Materials/);
	// the maps it names are the Mixamo bear's own (side-car PNGs, the cooked .model keeps only the diffuse)
	ApplyMaterialSet(device, *m_mesh, *m_materials, L"Engine/Shader/SkinnedVertexShader.hlsl");
}

void Enemy::SetupCollider()
{
	m_collider->SetOnProcessHitInfo(
		[this](std::vector<HitInfo> hitinfo)
		{
			if (IsDead()) return HitResult{};

			GameObject* hitBy = nullptr;
			bool hitbyCounterMove = false;
			SwingSide hitBySwing = SwingSide::Straight;

			for (auto& info : hitinfo)
			{
				if (IsAttackCollider(info.owner))
				{
					continue;
				}

				const GameObject* other = info.collide->owner;
				IAttacker* otherAttacker = dynamic_cast<IAttacker*>(info.collide->owner);
				bool otherIsAttack = otherAttacker != nullptr && otherAttacker->IsAttackCollider(info.collide);
				if (!otherIsAttack) continue;
				// the counter box only takes counter moves; anything else has to reach a real hurtbox
				if (info.owner == m_counterBox && !otherAttacker->IsCounterAttack()) continue;

				uint32_t attackId = otherAttacker->GetAttackId();
				auto it = m_lastHitAttackId.find(other);
				if (it != m_lastHitAttackId.end() && it->second == attackId)
				{
					Debug::Log(L"Enemy : same attack " + std::to_wstring(attackId) + L", ignored\n");
					continue;
				}

				m_lastHitAttackId[other] = attackId;
				hitBy = info.collide->owner;
				hitBySwing = otherAttacker->CurrentSwing();
				hitbyCounterMove = otherAttacker->IsCounterAttack();
				Debug::Log(L"Enemy: hit by attack " + std::to_wstring(attackId) + L"\n");
			}

			HitResult result{};

			if (hitBy == nullptr) return result;

			result.attacker = hitBy;
			result.victim = this;
			// which way the blow carries it, read here where the attacker stands and its attack runs: the reaction
			// that follows from the verdict leans this way, and the Director's push follows result.direction
			const DirectX::XMFLOAT3 push = HitReaction::Push(hitBy->transform->GetPosition(), transform->GetPosition(), hitBySwing, m_reactions.sideSwingDegrees);
			m_lastHit = HitReaction::Read(push, transform->GetRotation().y, m_reactions);
			result.direction = push;
			Debug::Log(L"Enemy : hit from " + Debug::ToWideString(HitReaction::FromName(m_lastHit.from)) + L" (side " +
				Debug::ToWideString(SwingSideName(hitBySwing)) + L"), pushed toward its right " + Fixed2(m_lastHit.towardRight) +
				L", back " + Fixed2(m_lastHit.towardBack) + L"\n");

			// pure classification (S2a): what KIND of hit this is for this body. The damage, the stagger gauge and
			// what follows are the Status resolver's verdict, read back in ReadVerdicts.
			if (hitbyCounterMove && m_stateMachine->GetCurrentState() == State::Attacking)
			{
				result.type = HitType::Counter;
				return result;
			}
			result.type = HitType::Normal;
			// Stagger gauge: only a FULL gauge sends it to Hurt (even out of an attack: that's the reward).
			// Already reacting (Hurt / Countered): the hit does damage only, unless the attacker's mode breaks it anyway.
			State current = m_stateMachine->GetCurrentState();
			result.staggerable = current != State::Hurt && current != State::Countered;
			return result;
		}
	);
	// Hurtboxes: one capsule per body part, each following its bone. Sizes are first guesses: tune them with
	// F1 -> Enemy -> Hurtboxes while the debug draw is on, then "Copy hurtbox values" and paste the lines back here.
	// radius / halfHeight = world units; offset = bone-local units (file cm, x0.02 by the model scale).
	m_hurtboxDefs = {
		//  bone                        radius  halfH   axis              offset (bone local)
		{ "mixamorig:Hips",             0.9f,   0.3f,   { 0, 1, 0 },      { 0, 10, 0 } },
		{ "mixamorig:Spine2",           1.0f,   0.5f,   { 0, 1, 0 },      { 0, 15, 0 } },
		{ "mixamorig:Head",             0.55f,  0.25f,  { 0, 1, 0 },      { 0, 12, 0 } },
		{ "mixamorig:LeftArm",          0.45f,  0.45f,  { 0, 1, 0 },      { 0, 15, 0 } },
		{ "mixamorig:RightArm",         0.45f,  0.45f,  { 0, 1, 0 },      { 0, 15, 0 } },
		{ "mixamorig:LeftForeArm",      0.4f,   0.45f,  { 0, 1, 0 },      { 0, 15, 0 } },
		{ "mixamorig:RightForeArm",     0.4f,   0.45f,  { 0, 1, 0 },      { 0, 15, 0 } },
		{ "mixamorig:LeftUpLeg",        0.55f,  0.5f,   { 0, 1, 0 },      { 0, 25, 0 } },
		{ "mixamorig:RightUpLeg",       0.55f,  0.5f,   { 0, 1, 0 },      { 0, 25, 0 } },
		{ "mixamorig:LeftLeg",          0.5f,   0.5f,   { 0, 1, 0 },      { 0, 20, 0 } }, // the old single hurtbox
		{ "mixamorig:RightLeg",         0.5f,   0.5f,   { 0, 1, 0 },      { 0, 20, 0 } },
	};

	for (const HurtboxDef& def : m_hurtboxDefs)
	{
		CapsuleCollider* box = m_collider->AddCapsuleCollider(def.bone, m_skeleton->GetBoneWorldTransform(def.bone),
			def.radius, def.halfHeight, def.axis, def.offset);
		std::string bone = def.bone;
		box->AddOnUpdate(
			[this, box, bone](float deltatime)
			{
				box->SetCenter(m_skeleton->GetBoneWorldTransform(bone));
			}
		);
		m_hurtboxes.push_back(box);
	}

	// the attack boxes' shapes are shared with the editor's preview (EnemyAttackFiles::kHitboxShapes)
	const EnemyAttackFiles::HitboxShape& left = EnemyAttackFiles::kHitboxShapes[EnemyAttackFiles::kLeftHand];
	m_handHitbox = m_collider->AddCapsuleCollider("RightHand", m_skeleton->GetBoneWorldTransform(left.bone),
		left.radius, left.halfHeight,
		{ 0.0f, 1.0f, 0.0f },
		{ 0.0f, left.offsetY, 0.0f },
		false
	);

	m_handHitbox->AddOnUpdate(
		[this, bone = std::string(left.bone)](float deltatime)
		{
			m_handHitbox->SetCenter(m_skeleton->GetBoneWorldTransform(bone));
		}
	);

	const EnemyAttackFiles::HitboxShape& right = EnemyAttackFiles::kHitboxShapes[EnemyAttackFiles::kRightHand];
	m_rightHandHitbox = m_collider->AddCapsuleCollider("RightHandAttack", m_skeleton->GetBoneWorldTransform(right.bone),
		right.radius, right.halfHeight,
		{ 0.0f, 1.0f, 0.0f },
		{ 0.0f, right.offsetY, 0.0f },
		false
	);
	m_rightHandHitbox->AddOnUpdate(
		[this, bone = std::string(right.bone)](float deltatime)
		{
			m_rightHandHitbox->SetCenter(m_skeleton->GetBoneWorldTransform(bone));
		}
	);

	// counter box: round the spine, off until UpdateCounterBox turns it on (Attacking only)
	m_counterBox = m_collider->AddCapsuleCollider("CounterBox", m_skeleton->GetBoneWorldTransform("mixamorig:Spine2"),
		m_counterBoxRadius, m_counterBoxHalfHeight, { 0.0f, 1.0f, 0.0f }, {}, false);
	m_counterBox->SetDebugColor({ 1.0f, 0.5f, 0.0f, 0.9f }); // orange: not a hurtbox

	// slam: one sphere halfway between both hands (they come down together)
	m_slamHitbox = m_collider->AddSphereCollider("Slam", DirectX::XMMatrixIdentity(), m_slamRadius, {}, false);
	const EnemyAttackFiles::HitboxShape& slam = EnemyAttackFiles::kHitboxShapes[EnemyAttackFiles::kSlam];
	m_slamHitbox->AddOnUpdate(
		[this, a = std::string(slam.bone), b = std::string(slam.bone2)](float deltatime)
		{
			DirectX::XMMATRIX left = m_skeleton->GetBoneWorldTransform(a);
			DirectX::XMMATRIX right = m_skeleton->GetBoneWorldTransform(b);
			DirectX::XMVECTOR middle = DirectX::XMVectorScale(DirectX::XMVectorAdd(left.r[3], right.r[3]), 0.5f);
			m_slamHitbox->SetCenter(DirectX::XMMatrixTranslationFromVector(middle));
		}
	);
}

void Enemy::SetupAnimation()
{
	m_skeleton->BindMesh(m_mesh->GetMeshData());
	m_timeline_playlist->AddTimeline(new EnemyIdleTimeline(m_animator), "idle");
	m_timeline_playlist->AddTimeline(new OneShotTimeline(m_animator, "monster_death"), "death");
	m_timeline_playlist->AddTimeline(new EnemyHurtTimeline(m_animator,
		[this](float t) { ApplyModelBend(t, HitReaction::Kind::Hurt); },
		[this] { m_skeleton->ClearBoneOffsets(); }),
		"hurt");
	m_timeline_playlist->AddTimeline(new EnemyCounterHurtTimeline(m_animator,
		[this](float t) { ApplyModelBend(t, HitReaction::Kind::Countered); },
		[this] { m_skeleton->ClearBoneOffsets();}),
		"countered"
	);

	// The attacks are data (Game/Assets/Timelines/Enemy/*.timeline). A file names a hitbox or a tracking behaviour;
	// these are the ones the enemy offers.
	// Same order as EnemyAttackFiles::kHitboxes / kTracking, where the names are written once (the editor checks the
	// files against those names too).
	BaseCollider* hitboxes[] = { m_handHitbox, m_rightHandHitbox, m_slamHitbox };
	// Every tracking window carries its own reach / warp numbers (the file), so one behaviour serves windows that end at
	// different distances. Combo tracking: turn + slide to the reach. The resets do nothing on purpose:
	// InterpolationTimelineTrack calls them EVERY frame outside their window (see TrackTargetCombo).
	const TimelineFile::Slot combo{ [this](float t, const TimelineFile::Reach& r) { TrackTargetCombo(t, r); }, [] {} };
	const TimelineFile::Slot tracking[] = {
		{ [this](float t, const TimelineFile::Reach& r) { TrackTarget(t, r, false); }, [this] { m_lastTrackProgress = -1.0f; } }, // swipe
		{ [this](float t, const TimelineFile::Reach& r) { TrackTarget(t, r, true); }, [this] { m_lastTrackProgress = -1.0f; } },  // swipeLand: lands exactly
		combo, combo, combo, combo, combo, // comboReach, hookReach, thrustReach, punchReach, closeReach
	};
	static_assert(std::size(hitboxes) == std::size(EnemyAttackFiles::kHitboxes), "one collider per offered hitbox name");
	static_assert(std::size(tracking) == std::size(EnemyAttackFiles::kTracking), "one function per offered tracking name");
	TimelineFile::Bindings& bindings = m_attackBindings;
	bindings.animator = m_animator;
	for (size_t i = 0; i < std::size(hitboxes); ++i) bindings.hitboxes.push_back({ EnemyAttackFiles::kHitboxes[i], hitboxes[i] });
	for (size_t i = 0; i < std::size(tracking); ++i) bindings.tracking.push_back({ EnemyAttackFiles::kTracking[i], tracking[i] });
	std::vector<EnemyAttackSlowdown::Attack>& attacks = m_attacks;
	for (const char* name : EnemyAttackFiles::kNames)
	{
		TimelineFile::Doc doc;
		AttackFile file;
		file.path = EnemyAttackFiles::PathOf(name);
		std::error_code ec;
		file.stamp = std::filesystem::last_write_time(file.path, ec); // read before the file: a save while loading is seen next check
		Timeline* timeline = TimelineFile::Load(file.path, bindings, doc);
		const bool refused = timeline == nullptr;
		if (refused)
		{
			// a one-frame stand-in, so a pick of this attack ends its Attacking state at once instead of waiting forever
			timeline = new Timeline(1);
			timeline->isLooping = false;
			Debug::Log(L"Enemy: the attack \"" + Debug::ToWideString(name) + L"\" is skipped (its timeline file was refused)\n");
		}
		m_timeline_playlist->AddTimeline(timeline, name);
		if (refused) m_refusedAttacks.push_back(name);
		attacks.push_back({ name, timeline, refused ? std::vector<EnemyAttackSlowdown::Hit>{} : EnemyAttackFiles::HitsOf(doc), refused });
		if (!refused) file.doc = doc;
		m_attackFiles.push_back(file);
	}

	// every hit's wind-up plays slower (enemy_attacks.json), placed from each hit's collider window
	m_slowdownApplied = EnemyAttackSlowdown::Apply(EnemyAttackSlowdown::kPath, attacks);
	m_directorEventNames = EnemyAttackEvents::Attach(EnemyAttackEvents::kPath, attacks,
		[this](const char* id, const std::string& name) { PostToDirector(id, name); });
	m_directorEventNames.push_back({ "EnemyRoar", "" });
	for (const EnemyAttackSlowdown::Attack& a : attacks) m_directorEventNames.push_back({ "EnemyAttackEnded", a.timeline });

	// Between attacks. Run / strafe loop until the state leaves; the roar is cut to its loud part.
	Timeline* run = new OneShotTimeline(m_animator, "monster_run");
	run->isLooping = true;
	m_timeline_playlist->AddTimeline(run, "run");
	Timeline* strafeLeft = new OneShotTimeline(m_animator, "monster_strafe_left");
	strafeLeft->isLooping = true;
	m_timeline_playlist->AddTimeline(strafeLeft, "strafe_left");
	Timeline* strafeRight = new OneShotTimeline(m_animator, "monster_strafe_right");
	strafeRight->isLooping = true;
	m_timeline_playlist->AddTimeline(strafeRight, "strafe_right");
	m_timeline_playlist->AddTimeline(new OneShotTimeline(m_animator, "roar", m_roarClipIn, m_roarClipOut), "roar_once"); // "idle" already loops the whole roar
	Timeline* introHold = new OneShotTimeline(m_animator, "roar", m_roarClipIn, m_roarClipOut);
	introHold->playSpeed = 0.0f; // stays on its first frame
	m_timeline_playlist->AddTimeline(introHold, "intro_hold");
}

void Enemy::SetupStateMachine()
{
	// Idle: only before the fight has a target (and after the player is down). Picks where to go once a target exists.
	StateNode<State> idle(L"Idle");
	idle.SetOnEnter([this] { m_timeline_playlist->Play("idle"); });
	idle.SetOnUpdate([this](float deltaTime)
		{
			if (m_attackCooldown > 0.0f) m_attackCooldown -= deltaTime;
		}
	);
	idle.AddTransition(State::Strafing, [this] { return m_target != nullptr && m_attackCooldown > 0.0f; });
	idle.AddTransition(State::Roaring, [this] { return CanStartAttack(); });
	idle.AddTransition(State::Approaching, [this] { return m_target != nullptr && m_attackCooldown <= 0.0f; });

	// Strafing: the cooldown. Circles the player to a random side, keeps facing them.
	StateNode<State> strafing(L"Strafing");
	strafing.SetOnEnter([this]
		{
			m_strafeSign = (m_rng() % 2 == 0) ? 1.0f : -1.0f;
			m_timeline_playlist->Play(m_strafeSign > 0.0f ? "strafe_right" : "strafe_left");
		}
	);
	strafing.SetOnUpdate([this](float deltaTime)
		{
			if (m_attackCooldown > 0.0f) m_attackCooldown -= deltaTime;
			float side = m_flipStrafe ? -m_strafeSign : m_strafeSign;
			OrbitTarget(side * m_strafeSpeed * deltaTime);
			TurnTowardTarget(m_trackDegPerFrame);
		}
	);
	strafing.AddTransition(State::Idle, [this] { return m_target == nullptr; });
	strafing.AddTransition(State::Roaring, [this] { return CanStartAttack(); });                                // in range: roar first
	strafing.AddTransition(State::Approaching, [this] { return m_attackCooldown <= 0.0f; });                    // too far: run in

	// Approaching: run at the player, then go straight into the hooks (no roar).
	StateNode<State> approaching(L"Approaching");
	approaching.SetOnEnter([this]
		{
			m_pendingAttack = kRunInAttacks[m_rng() % kRunInAttackCount]; // basic or pattern 1, 50 / 50
			if (m_repeatAttack >= 0) m_pendingAttack = EnemyAttackFiles::kNames[m_repeatAttack]; // after the pick: same rng stream
			ApplyHeadlessAttack(); // headless: after the normal pick, so the rng stream stays the same as an unforced run
			m_timeline_playlist->Play("run");
		}
	);
	approaching.SetOnUpdate([this](float deltaTime)
		{
			TurnTowardTarget(m_trackDegPerFrame);
			MoveForward(m_runSpeed * deltaTime); // along the facing, so it curves into the turn like a real run
		}
	);
	approaching.AddTransition(State::Idle, [this] { return m_target == nullptr; });
	approaching.AddTransition(State::Attacking, [this] { return DistanceToTarget() <= m_runInDistance; });

	// Roaring: in range after the cooldown. Roar (cut to 2 s), then an attack from the cycle.
	StateNode<State> roaring(L"Roaring");
	roaring.SetOnEnter([this]
		{
			m_pendingAttack = PickAttack();
			if (m_repeatAttack >= 0) m_pendingAttack = EnemyAttackFiles::kNames[m_repeatAttack]; // after the pick: the cycle goes on
			ApplyHeadlessAttack(); // headless: after the normal pick, so the rng stream stays the same as an unforced run
			m_timeline_playlist->Play("roar_once", true);
			PostToDirector("EnemyRoar", "");
		}
	);
	roaring.SetOnUpdate([this](float deltaTime) { TurnTowardTarget(m_trackDegPerFrame); });
	roaring.AddTransition(State::Idle, [this] { return m_target == nullptr; });
	roaring.AddTransition(State::Attacking, [this] { return m_timeline_playlist->IsCurrentFinished(); });

	StateNode<State> attacking(L"Attacking");
	attacking.SetOnEnter([this]
		{
			++m_actionStatus.attackId;
			UseReloadedAttack(m_pendingAttack); // a file saved since its last start plays from this start
			m_timeline_playlist->Play(m_pendingAttack);
		}
	);
	attacking.SetOnExit([this]
		{
			m_attackCooldown = m_attackCooldownTime;
			PostToDirector("EnemyAttackEnded", m_pendingAttack); // however it ends: a reaction to its wind-up lets go
		});
	attacking.AddTransition(State::Strafing, [this] { return m_timeline_playlist->IsCurrentFinished(); });

	StateNode<State> countered(L"Countered");
	countered.SetOnEnter([this] { m_timeline_playlist->Play("countered", true); });
	countered.SetOnExit([this] { m_attackCooldown = m_attackCooldownTime; m_characterStatus.isCountered = false;});
	countered.AddTransition(State::Strafing, [this] { return m_timeline_playlist->IsCurrentFinished(); });

	// Hurt: only when the stagger gauge is full (see SetupCollider). Hits in here do damage but don't restart it,
	// except a break the attacker's mode forces (ReadVerdicts restarts the clip).
	StateNode<State> hurt(L"Hurt");
	hurt.SetOnEnter([this] { m_timeline_playlist->Play("hurt", true); });
	hurt.SetOnExit([this] { m_attackCooldown = m_attackCooldownTime; });
	hurt.AddTransition(State::Strafing, [this] { return m_timeline_playlist->IsCurrentFinished(); });

	StateNode<State> dead(L"Dead");
	dead.SetOnEnter([this] { m_timeline_playlist->Play("death", true); });

	m_stateMachine->AddState(State::Idle, idle);
	m_stateMachine->AddState(State::Strafing, strafing);
	m_stateMachine->AddState(State::Approaching, approaching);
	m_stateMachine->AddState(State::Roaring, roaring);
	m_stateMachine->AddState(State::Attacking, attacking);
	m_stateMachine->AddState(State::Hurt, hurt);
	m_stateMachine->AddState(State::Dead, dead);
	m_stateMachine->AddState(State::Countered, countered);

	m_stateMachine->AddAnyTransition(State::Dead, [this]
		{
			return IsDead();
		}
	);

	m_stateMachine->AddAnyTransition(State::Countered, [this]
		{
			return m_characterStatus.isCountered && !IsDead();
		}
	);
	// A full stagger gauge breaks the attack's hyper armor too (that's the reward), so no Attacking check here any more.
	m_stateMachine->AddAnyTransition(State::Hurt, [this]
		{
			return m_characterStatus.isHurt && m_stateMachine->GetCurrentState() != State::Countered && !IsDead();
		}
	);
	m_stateMachine->Start(State::Idle);
}

bool Enemy::CanStartAttack() const
{
	return m_target != nullptr && m_attackCooldown <= 0.0f && DistanceToTarget() <= m_attackRange;
}

float Enemy::DistanceToTarget() const
{
	if (m_target == nullptr) return FLT_MAX;
	DirectX::XMFLOAT3 pos = transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = m_target->transform->GetPosition();
	float dx = targetPos.x - pos.x;
	float dz = targetPos.z - pos.z;

	return sqrtf(dx * dx + dz * dz);
}

void Enemy::TrackTarget(float progress, const TimelineFile::Reach& reach, bool landExactly)
{
	m_trackedThisFrame = true;
	if (progress == m_lastTrackProgress) return;
	float lastProgress = m_lastTrackProgress;
	m_lastTrackProgress = progress;

	// The body twists into the slam direction little by little (0 at the start of the wind-up, full at the lock) ...
	float w = progress * progress * (3.0f - 2.0f * progress); // smoothstep
	float bodyOffset = m_strikeYawOffset * w;
	TurnTowardTarget(m_trackDegPerFrame, bodyOffset);
	if (landExactly) LandAtReach(reach.reach, reach.maxStep, progress, lastProgress);
	else WarpToStrikeDistance(reach);

	// ... while the neck turns the same amount back, so the FACE stays on the target the whole wind-up.
	m_headTwistDeg = -bodyOffset * m_headTwistShare;
}

// Punches / hooks / slam: face the target and slide to the window's reach. No yaw offset or head twist (those are the swipe's).
void Enemy::TrackTargetCombo(float progress, const TimelineFile::Reach& reach)
{
	// hit stop calls the track again with the same t: don't turn twice. A new window never starts at the
	// last window's t, so the guard needs no reset.
	if (progress == m_lastComboProgress) return;
	float lastProgress = m_lastComboProgress;
	m_lastComboProgress = progress;

	TurnTowardTarget(m_trackDegPerFrame);
	LandAtReach(reach.reach, reach.maxStep, progress, lastProgress);
}

// Slide so that at the END of the tracking window the target is exactly `reach` away: the rest of the gap
// is split over the frames left (t goes 0 .. (n-1)/n, so the last frame closes it all). The player then
// stands where the coming hit ends. First frame of a window (t went back): no previous t, so wait a frame.
void Enemy::LandAtReach(float reach, float maxStep, float progress, float lastProgress)
{
	if (m_target == nullptr || lastProgress < 0.0f || progress <= lastProgress) return;

	DirectX::XMFLOAT3 pos = transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = m_target->transform->GetPosition();
	float dx = targetPos.x - pos.x;
	float dz = targetPos.z - pos.z;
	float distance = sqrtf(dx * dx + dz * dz);
	if (distance < FLT_EPSILON) return;

	float framesLeftShare = (std::min)(1.0f, (progress - lastProgress) / (std::max)(1e-4f, 1.0f - progress));
	float step = std::clamp((distance - reach) * framesLeftShare, -maxStep, maxStep); // + = step in
	pos.x += dx / distance * step;
	pos.z += dz / distance * step;
	StageMover::Move(this, pos);
}

// A hitbox switching ON starts a new hit. Without this the whole combo shares one attackId,
// and the player's "same attack, ignored" check lets only the first hit of a combo land.
// On only while attacking: that's the only time a counter can land (see the Counter check in SetupCollider).
// Placed here, not in the collider's own update, so it's in place on the frame it turns on.
void Enemy::UpdateCounterBox()
{
	bool on = m_stateMachine->GetCurrentState() == State::Attacking && !IsDead();
	m_counterBox->SetEnable(on);
	if (!on) return;
	m_counterBox->SetRadius(m_counterBoxRadius);
	m_counterBox->SetHalfHeight(m_counterBoxHalfHeight);
	m_counterBox->SetCenter(m_skeleton->GetBoneWorldTransform("mixamorig:Spine2"));
}

void Enemy::UpdateAttackIds()
{
	BaseCollider* attackColliders[] = { m_handHitbox, m_rightHandHitbox, m_slamHitbox };
	for (int i = 0; i < 3; ++i)
	{
		bool on = attackColliders[i]->IsEnabled();
		if (on && !m_attackColliderWasOn[i])
		{
			++m_actionStatus.attackId;
			// The Collider component ran BEFORE the timeline switched this box on, so its center is still old
			// (the slam's is still 0,0,0). Move it to the bone now, before DemoScene checks the hits.
			attackColliders[i]->Update(0.0f);
			if (attackColliders[i] == m_slamHitbox) EmitSlamRing(m_slamHitbox->GetCenterPosition());
		}
		m_attackColliderWasOn[i] = on;
	}
}

void Enemy::PostToDirector(const char* id, const std::string& name)
{
	if (m_directorInbox == nullptr) return;
	Event e;
	e.id = id;
	e.lifetime = EventLifetime::Tick;
	e.clock = DurationClock::World;
	e.payload.source = this;
	e.payload.other = m_target;
	e.payload.position = transform->GetPosition();
	e.payload.name = name;
	m_directorInbox->Post(e);
}

bool Enemy::StrikePoint(DirectX::XMFLOAT3& out) const
{
	// the slam box first: during the slam both hands are in it too
	for (const BaseCollider* box : { (const BaseCollider*)m_slamHitbox, (const BaseCollider*)m_rightHandHitbox, (const BaseCollider*)m_handHitbox })
		if (box != nullptr && box->IsEnabled()) { out = box->GetCenterPosition(); return true; }
	return false;
}

DirectX::XMFLOAT3 Enemy::BodyCenter() const
{
	DirectX::XMFLOAT3 c;
	DirectX::XMStoreFloat3(&c, m_skeleton->GetBoneWorldTransform("mixamorig:Spine2").r[3]);
	return c;
}

void Enemy::ReleaseCounterHold()
{
	if (!m_counterHold) return;
	m_counterHold = false;
	m_timeline_playlist->Unfreeze();
	if (!IsDead()) m_characterStatus.isCountered = true; // -> Countered (the hurt clip + bend) on the next update
}

void Enemy::HoldForFury()
{
	m_furyHold = true;
	m_timeline_playlist->Freeze(kFuryHoldFreezeFrames);
}

void Enemy::ReleaseFuryHold()
{
	if (!m_furyHold) return;
	m_furyHold = false;
	m_timeline_playlist->Unfreeze();
}

void Enemy::PlayIntroHold() { m_timeline_playlist->Play("intro_hold", true); }
void Enemy::PlayIntroRoar() { m_timeline_playlist->Play("roar_once", true); }
void Enemy::EmitLandingDust() { EmitSlamRing(transform->GetPosition()); }
bool Enemy::IsTimelineFinished() const { return m_timeline_playlist->IsCurrentFinished(); }

void Enemy::EmitSlamRing(DirectX::XMFLOAT3 center)
{
	if (m_particles == nullptr) return;

	const float groundY = transform->GetPosition().y + 0.05f; // the sphere center is up at the hands; the dust starts at the feet
	const DirectX::XMFLOAT4 dustColor{ 1.0f, 0.55f, 0.2f, 1.0f }; // TUNE
	// the textured dust rolling out + the flat ring on the sand is the Director's cue (director.json "slam_landed");
	// the enemy only reports where it landed (D-08: actors post to the Director's inbox)
	if (m_directorInbox != nullptr)
	{
		Event landed;
		landed.id = "SlamLanded";
		landed.lifetime = EventLifetime::Tick;
		landed.clock = DurationClock::World;
		landed.payload = { this, nullptr, { center.x, groundY, center.z }, 0.0f };
		m_directorInbox->Post(landed);
	}

	SparkBurst middle;
	middle.position = { center.x, groundY, center.z };
	middle.direction = { 0.0f, 0.3f, 0.0f };
	middle.count = 24;
	middle.spread = 1.5f;   // almost every direction, mostly flat
	middle.speedMin = 2.0f;
	middle.speedMax = 6.0f;
	middle.length = 0.3f;
	middle.color = dustColor;
	m_particles->Emit(middle);

	for (int i = 0; i < m_slamRingPoints; ++i)
	{
		float angle = DirectX::XM_2PI * i / m_slamRingPoints;
		float dx = cosf(angle);
		float dz = sinf(angle);

		SparkBurst edge;
		edge.position = { center.x + dx * m_slamRadius, groundY, center.z + dz * m_slamRadius };
		edge.direction = { dx * 0.3f, 1.0f, dz * 0.3f }; // up and a little outward
		edge.count = 4;
		edge.spread = 0.25f;
		edge.speedMin = 3.0f;
		edge.speedMax = 6.0f;
		edge.lifeMin = 0.25f;
		edge.lifeMax = 0.45f;
		edge.length = 0.3f;
		edge.color = dustColor;
		m_particles->Emit(edge);
	}
}

const char* Enemy::PickAttack()
{
	if (m_forcedAttack >= 0 && m_forcedAttack < kAttackCount) return kAttackNames[m_forcedAttack];

	const char* name = kAttackNames[m_nextAttack];
	m_nextAttack = (m_nextAttack + 1) % kAttackCount;
	return name;
}

void Enemy::CycleRepeatAttack()
{
	constexpr int kCount = (int)std::size(EnemyAttackFiles::kNames);
	m_repeatAttack = m_repeatAttack + 1 < kCount ? m_repeatAttack + 1 : -1;
	if (m_repeatAttack < 0) { Debug::Log(L"Enemy: repeat attack off (it picks its attacks again)\n"); return; }
	const std::string next = m_repeatAttack + 1 < kCount ? EnemyAttackFiles::kNames[m_repeatAttack + 1] : std::string("off");
	Debug::Log(L"Enemy: repeat attack \"" + Debug::ToWideString(EnemyAttackFiles::kNames[m_repeatAttack]) + L"\": every attack is this one (" +
		Debug::ToWideString(m_test.repeatKeyName.c_str()) + L" again: " + Debug::ToWideString(next.c_str()) + L")\n");
}

void Enemy::WatchAttackFiles()
{
	if (m_test.fileCheckTicks <= 0 || ++m_fileCheckTick % m_test.fileCheckTicks != 0) return;
	for (size_t i = 0; i < m_attackFiles.size(); ++i)
	{
		std::error_code ec;
		const auto stamp = std::filesystem::last_write_time(m_attackFiles[i].path, ec);
		if (ec || stamp == m_attackFiles[i].stamp) continue; // gone for a moment (an editor replacing it): next check
		m_attackFiles[i].stamp = stamp;
		ReloadAttack(i);
	}
}

// The same load as at start (the file's check against the names this enemy offers), then the slow wind-ups placed
// with enemy_attacks.json checked whole again, then the Director's beats. Anything refused: the attack keeps the
// timeline it plays now.
void Enemy::ReloadAttack(size_t index)
{
	AttackFile& file = m_attackFiles[index];
	const std::string name = EnemyAttackFiles::kNames[index];
	const std::wstring wname = Debug::ToWideString(name.c_str());
	TimelineFile::Doc doc;
	Timeline* timeline = TimelineFile::Load(file.path, m_attackBindings, doc);
	if (timeline == nullptr)
	{
		Debug::Log(L"Enemy: the changed \"" + wname + L"\" file is refused (problems above), the attack keeps the timeline it had\n");
		return;
	}
	std::vector<EnemyAttackSlowdown::Attack> attacks = m_attacks;
	attacks[index] = { name, timeline, EnemyAttackFiles::HitsOf(doc), false };
	if (m_slowdownApplied)
	{
		std::vector<std::vector<EnemyAttackSlowdown::Window>> own;
		for (size_t i = 0; i < m_attackFiles.size(); ++i)
			own.push_back(attacks[i].refused ? std::vector<EnemyAttackSlowdown::Window>{} : EnemyAttackFiles::OwnWindowsOf(i == index ? doc : m_attackFiles[i].doc));
		std::vector<std::string> problems;
		if (!EnemyAttackSlowdown::ApplyOne(EnemyAttackSlowdown::kPath, attacks, own, index, problems))
		{
			std::wstring msg = L"Enemy: the changed \"" + wname + L"\" file is refused, " + Debug::ToWideString(EnemyAttackSlowdown::kPath) +
				L" does not fit it (" + std::to_wstring(problems.size()) + L" problems), the attack keeps the timeline it had:\n";
			for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
			Debug::Log(msg);
			delete timeline;
			return;
		}
	}
	EnemyAttackEvents::Attach(EnemyAttackEvents::kPath, attacks, [this](const char* id, const std::string& n) { PostToDirector(id, n); }, name);
	delete file.reloaded; // saved twice before its next start: the newer one wins
	file.reloaded = timeline;
	file.reloadedDoc = doc;
	Debug::Log(L"Enemy: \"" + wname + L"\" reloaded from " + Debug::ToWideString(file.path.c_str()) + L", it plays from its next start\n");
}

void Enemy::UseReloadedAttack(const std::string& name)
{
	for (size_t i = 0; i < m_attackFiles.size(); ++i)
	{
		AttackFile& file = m_attackFiles[i];
		if (name != EnemyAttackFiles::kNames[i] || file.reloaded == nullptr) continue;
		if (!m_timeline_playlist->Replace(name, file.reloaded)) { file.reloaded = nullptr; return; } // deleted, logged by the playlist
		m_attacks[i].target = file.reloaded;
		m_attacks[i].hits = EnemyAttackFiles::HitsOf(file.reloadedDoc);
		m_attacks[i].refused = false;
		file.doc = file.reloadedDoc;
		file.reloaded = nullptr;
		std::wstring reaches;
		for (const TimelineFile::Track& t : file.doc.tracks)
			if (t.kind == TimelineFile::Kind::Tracking)
				reaches += L" " + Debug::ToWideString(t.id.c_str()) + L" reach " + Fixed2(t.reach.reach);
		Debug::Log(L"Enemy: \"" + Debug::ToWideString(name.c_str()) + L"\" plays its reloaded file from this attack" +
			(reaches.empty() ? L"" : L" (tracking:" + reaches + L")") + L"\n");
		return;
	}
}

// Step along the facing (rot.y = 0 faces +Z).
void Enemy::MoveForward(float distance)
{
	DirectX::XMFLOAT3 pos = transform->GetPosition();
	float yawRad = DirectX::XMConvertToRadians(transform->GetRotation().y);
	pos.x += sinf(yawRad) * distance;
	pos.z += cosf(yawRad) * distance;
	StageMover::Move(this, pos);
}

// Walk around the target on a circle, keeping the distance. + = to the enemy's right while it faces the target.
void Enemy::OrbitTarget(float arcLength)
{
	if (m_target == nullptr) return;

	DirectX::XMFLOAT3 pos = transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = m_target->transform->GetPosition();
	float dx = pos.x - targetPos.x; // target -> me
	float dz = pos.z - targetPos.z;
	float radius = sqrtf(dx * dx + dz * dz);
	if (radius < FLT_EPSILON) return;

	// facing the target, my right is (dz, -dx) / radius (same right = (-cos yaw, sin yaw) as Player::ReadInput),
	// so a + angle turns target->me that way
	float angle = arcLength / radius;
	float c = cosf(angle);
	float s = sinf(angle);
	pos.x = targetPos.x + dx * c + dz * s;
	pos.z = targetPos.z - dx * s + dz * c;
	StageMover::Move(this, pos);
}

void Enemy::StartFlinch()
{
	m_flinchTime = 0.0f;
	StartLean(HitReaction::Kind::Flinch);
}

void Enemy::StartLean(HitReaction::Kind kind)
{
	HitReaction::Lean lean = m_lastHit;
	if (lean.push.x == 0.0f && lean.push.z == 0.0f)
	{
		// no blow yet (F1's test button): as if hit straight from the front
		const float yaw = DirectX::XMConvertToRadians(transform->GetRotation().y);
		lean = HitReaction::Read({ -sinf(yaw), 0.0f, -cosf(yaw) }, transform->GetRotation().y, m_reactions);
	}
	m_lean[(int)kind] = lean;
	Debug::Log(L"Enemy : " + Debug::ToWideString(HitReaction::KindName(kind)) + L" leans " +
		Fixed2(lean.degrees[(int)kind]) + L" deg away from the hit from " +
		Debug::ToWideString(HitReaction::FromName(lean.from)) + L"\n");
}

// A hit that didn't stagger: a short spine bend on top of whatever is playing (the attack keeps going).
void Enemy::UpdateFlinch(float deltaTime)
{
	if (m_flinchTime < 0.0f) return;

	// Hurt / Countered bend the same bone with their own track: let them have it
	State current = m_stateMachine->GetCurrentState();
	if (current == State::Hurt || current == State::Countered || current == State::Dead)
	{
		m_flinchTime = -1.0f;
		return;
	}

	// a hit stop holds the clip on its frame, and the hurt / countered bends (timeline tracks) hold with it: the flinch
	// holds too, so the frozen moment shows the full lean and it eases off once time runs again. The Fury and counter
	// holds also freeze the timeline but are not that moment: there the flinch keeps easing off as it did
	const bool hitStop = m_timeline_playlist->IsFrozen() && !m_furyHold && !m_counterHold;
	if (!hitStop) m_flinchTime += deltaTime;
	float t = m_flinchTime / m_flinchSeconds;
	if (t >= 1.0f)
	{
		m_flinchTime = -1.0f;
		m_skeleton->RemoveBoneOffset(m_bendBoneName); // ONLY the bend: the neck twist may still be on
		return;
	}
	ApplyModelBend(t, HitReaction::Kind::Flinch);
}

// Neck counter-twist. Tracking sets it; after the lock it returns to 0, so the head follows the slam.
void Enemy::UpdateHeadTwist(float deltaTime)
{
	if (!m_trackedThisFrame && m_headTwistDeg != 0.0f)
	{
		float back = m_headReturnDegPerSec * deltaTime;
		if (fabsf(m_headTwistDeg) <= back) m_headTwistDeg = 0.0f;
		else m_headTwistDeg -= (m_headTwistDeg > 0.0f ? back : -back);
	}
	m_trackedThisFrame = false;

	if (m_headTwistDeg == 0.0f)
	{
		// Done: drop ONLY the neck offset (a hurt / countered leg bend may still be running)
		if (m_headTwistApplied) { m_skeleton->RemoveBoneOffset(m_neckBoneName); m_headTwistApplied = false; }
		return;
	}

	DirectX::XMVECTOR quat = DirectX::XMQuaternionRotationAxis(DirectX::XMLoadFloat3(&m_headTwistAxis), DirectX::XMConvertToRadians(m_headTwistDeg));
	BoneTransform offset{};
	offset.position = { 0.0f, 0.0f, 0.0f };
	offset.scale = { 1.0f, 1.0f, 1.0f };
	DirectX::XMStoreFloat4(&offset.rotation, quat);
	m_skeleton->SetBoneOffset(m_neckBoneName, offset); // rotation is applied after the clip's, around an axis of the parent (Spine2) space
	m_headTwistApplied = true;
}

// Motion warping, light version: while the wind-up tracks the target, also slide toward / away from it,
// so that at release (end of the tracking window) the distance matches the clip's baked lunge.
// Result: a target that stands still gets hit, wherever it stood when the attack started.
void Enemy::WarpToStrikeDistance(const TimelineFile::Reach& reach)
{
	if (m_target == nullptr) return;

	DirectX::XMFLOAT3 pos = transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = m_target->transform->GetPosition();
	float dx = targetPos.x - pos.x;
	float dz = targetPos.z - pos.z;
	float distance = sqrtf(dx * dx + dz * dz);
	if (distance < FLT_EPSILON) return;

	float error = distance - reach.reach;     // + = too far (step in), - = too close (step back)
	float step = std::clamp(error * reach.warpGain, -reach.maxStep, reach.maxStep);

	pos.x += dx / distance * step;
	pos.z += dz / distance * step;
	StageMover::Move(this, pos);
}

void Enemy::TurnTowardTarget(float maxDegrees, float yawOffset)
{
	if (m_target == nullptr) return;

	DirectX::XMFLOAT3 pos = transform->GetPosition();
	DirectX::XMFLOAT3 targetPos = m_target->transform->GetPosition();
	DirectX::XMFLOAT3 rot = transform->GetRotation();

	float targetYaw = DirectX::XMConvertToDegrees(atan2f(targetPos.x - pos.x, targetPos.z - pos.z));
	targetYaw += yawOffset; // the swipe slams off to one side of the facing: aim that much the other way

	// Shortest way around: wrap the difference into [-180, 180]
	float diff = fmodf(targetYaw - rot.y + 540.0f, 360.0f) - 180.0f;
	if (diff > maxDegrees) diff = maxDegrees;
	if (diff < -maxDegrees) diff = -maxDegrees;

	rot.y += diff;
	rot.y = fmodf(rot.y, 360.0f);
	transform->SetRotation(rot);
}

void Enemy::ApplyModelBend(float progress, HitReaction::Kind kind)
{
	const HitReaction::Lean& lean = m_lean[(int)kind];
	float easedOut = (1.0f - progress) * (1.0f - progress); // ease-out: snap in, settle back to neutral
	float angleRad = DirectX::XMConvertToRadians(lean.degrees[(int)kind] * easedOut);

	// tip the spine's top the way the blow carries it: the world axis up x push, brought into the space the offset
	// rotates in (the bone's parent), so it leans away from the hit whatever the clip's pose
	const DirectX::XMVECTOR worldAxis = DirectX::XMVectorSet(lean.push.z, 0.0f, -lean.push.x, 0.0f);
	if (DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(worldAxis)) < FLT_EPSILON) return;
	const DirectX::XMMATRIX toParent = DirectX::XMMatrixInverse(nullptr, m_skeleton->GetParentWorldTransform(m_bendBoneName));
	DirectX::XMVECTOR axis = DirectX::XMVector3Normalize(DirectX::XMVector3TransformNormal(worldAxis, toParent));
	DirectX::XMVECTOR quat = DirectX::XMQuaternionRotationAxis(axis, angleRad);

	BoneTransform offset{};
	offset.position = { 0.0f, 0.0f, 0.0f };
	offset.scale = { 1.0f, 1.0f, 1.0f };
	DirectX::XMStoreFloat4(&offset.rotation, quat);

	m_skeleton->SetBoneOffset(m_bendBoneName, offset);
}

const char* Enemy::StateName() const
{
	static const char* kNames[] = { "Idle", "Strafing", "Approaching", "Roaring", "Attacking", "Hurt", "Countered", "Dead" }; // State order
	return kNames[(int)m_stateMachine->GetCurrentState()];
}

// The Status resolver's verdict on last tick's hits (D-03: the verdict enters no state; the enemy's own transitions
// read the flags set here). Same tick order as before S2a: the hit lambda used to set these flags while the hits
// were checked, and the state machine read them on the next update; now the board carries them there.
void Enemy::ReadVerdicts()
{
	m_events.BeginTick();
	if (const Event* damaged = m_events.Find(StatusResolver::kDamaged))
		Debug::Log(L"Enemy : HP " + std::to_wstring((int)m_attributes.Value(m_hpSlot)) + L"/" + std::to_wstring(kMaxHp) +
			L" (-" + std::to_wstring((int)damaged->payload.value) + L")\n");
	if (m_events.Has(StatusResolver::kDied)) Debug::Log(L"Enemy : dead\n");
	if (m_events.Has(StatusResolver::kCountered))
	{
		StartLean(HitReaction::Kind::Countered);
		// not Countered yet: hold the attacking frame until the knockback starts (ReleaseCounterHold)
		m_counterHold = true;
		m_counterHoldFrames = 0;
		m_timeline_playlist->Freeze(kCounterHoldMaxFrames + 10);
		Debug::Log(L"Enemy : Counter!\n");
	}
	// a forced break while Countered is ignored: the counter's knockback is the player's reward and plays out
	if (m_events.Has(StatusResolver::kStaggerBroke) && m_stateMachine->GetCurrentState() != State::Countered)
	{
		m_characterStatus.isHurt = true;
		StartLean(HitReaction::Kind::Hurt);
		Debug::Log(L"Enemy : staggered\n");
		// already in Hurt, the state machine does not re-enter it: start the clip (and its bend) again from frame 0
		if (m_stateMachine->GetCurrentState() == State::Hurt && !IsDead())
		{
			m_timeline_playlist->Play("hurt", true);
			Debug::Log(L"Enemy : hurt restarted\n");
		}
	}
	if (m_events.Has(StatusResolver::kFlinched)) StartFlinch();
	m_events.EndTick(ClockSteps{ 1.0f, GameTime::GetTimeScale(), GameTime::GetTimeScale() });
}