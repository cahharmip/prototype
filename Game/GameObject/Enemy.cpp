#include "Enemy.h"
#include "../../Engine/Core/VfxLibrary.h"
#include "../../Engine/Core/MaterialFile.h"
#include "../../Engine/Core/ResourceManager.h"
#include "../Timeline/EnemyIdleTimeline.h"
#include "../Timeline/EnemyHurtTimeline.h"
#include "../Timeline/EnemyCounterHurtTimeline.h"
#include "../Timeline/OneShotTimeline.h"
#include "IAttacker.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../../Engine/Core/ParticleSystem.h"
#include "../../Engine/Core/GameTime.h"
#include "../Scene/StatusResolver.h"
#include "HitMotion.h"
#include "StageMover.h"
#include <algorithm>
#include <cassert>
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
	// its C++ dust ring drops where this attack box opens (the slam), as wide as the box, and the intro's landing dust
	// is the same ring: its body must have it
	constexpr const char* kSlamRingBox = "slam";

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
}

bool Enemy::Load(const std::string& actorId, const std::string& actorFile, const AttributeSet& fileAttributes, std::vector<std::string>& problems)
{
	const size_t before = problems.size();
	ActorBody::BodyDef def;
	// a body that does not parse has no trustworthy collider list: its own problems are the whole story
	if (!ActorBody::ParseBodyFile(actorFile, def, problems)) return false;
	auto slam = std::find_if(def.colliders.begin(), def.colliders.end(), [](const ActorBody::ColliderDef& c) { return c.id == kSlamRingBox; });
	if (slam == def.colliders.end()) problems.push_back(std::string("body.colliders: no collider \"") + kSlamRingBox + "\" (its dust ring drops where it opens)");
	else if (slam->role != ActorBody::ColliderRole::Attack) problems.push_back(std::string("body.colliders (") + kSlamRingBox + "): its dust ring drops where it opens as an attack, its \"role\" must be attack");
	// its attacks are the files in its timeline folder; the attacks its own C++ picks by name must be among them, or
	// a pick would play nothing (what a file names is checked when it loads: a refused file only skips that attack)
	const std::vector<std::string> names = ActorTimelines::NamesOf(actorId);
	std::vector<std::string> picked(std::begin(kAttackNames), std::end(kAttackNames));
	for (const char* name : kRunInAttacks)
		if (std::find(picked.begin(), picked.end(), name) == picked.end()) picked.push_back(name);
	for (const std::string& name : picked)
		if (std::find(names.begin(), names.end(), name) == names.end())
			problems.push_back("timelines: it picks the attack \"" + name + "\", there is no " + ActorTimelines::PathOf(actorId, name));
	// its HP and stagger gauge are the actor file's attributes (the Actor tab edits them); the Status resolver is
	// the only writer of them during the fight
	const int hp = fileAttributes.Find("hp"), stagger = fileAttributes.Find("stagger");
	if (hp < 0) problems.push_back("attributes: no \"hp\" (the enemy's health)");
	if (stagger < 0) problems.push_back("attributes: no \"stagger\" (its max = how many staggering hits send it to Hurt)");
	else if (fileAttributes.Decls()[stagger].max < 1.0f) problems.push_back("attributes (stagger): \"max\" must be at least 1");
	if (problems.size() != before) return false;
	if (!ActorBody::LoadBodyFiles(def, *m_mesh, m_materials, problems)) return false;
	const AttributeDecl& staggerDecl = fileAttributes.Decls()[stagger];
	m_attributes.Declare(fileAttributes.Decls()[hp]);
	m_attributes.Declare(staggerDecl);
	// the gauge's size, kept as its own attribute so an effect could change it; it starts at the stagger max
	m_attributes.Declare({ "staggerMax", "Stagger gauge", staggerDecl.max, 1.0f, staggerDecl.max });
	m_hpSlot = m_attributes.Find("hp");
	m_staggerSlot = m_attributes.Find("stagger");
	m_staggerMaxSlot = m_attributes.Find("staggerMax");
	m_body = std::move(def);
	m_actorId = actorId;
	m_attackNames = names;
	return true;
}

void Enemy::Init(ID3D11Device* device)
{
	HitReaction::Load(HitReaction::kPath, m_reactions);
	EnemyAttackTest::Load(EnemyAttackTest::kPath, m_test);
	transform->SetRotation(0.0f, m_body.yaw, 0.0f);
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
	// held for a Fury: its states get no time (no strafe, no run-in, no cooldown), so it stands where it is. A Fury
	// strike staggers it (status.json), and that reaction plays: in Hurt it gets its time (the world's slow-down
	// still applies), so the blow shows; when the hurt ends it is held again until the next strike
	const State now = m_stateMachine->GetCurrentState();
	const bool reacting = m_furyHold && (now == State::Hurt || now == State::PhaseBreak);
	GameObject::Update(m_furyHold && !reacting ? 0.0f : deltaTime);
	if (m_furyHold)
	{
		// a hit stop on it (each Fury strike) replaces the freeze with a short one: freeze it again
		if (!reacting && !m_timeline_playlist->IsFrozen()) m_timeline_playlist->Freeze(kFuryHoldFreezeFrames);
		for (BaseCollider* box : m_attackBoxes) box->SetEnable(false);
	}
	if (now == State::PhaseBreak)
		for (BaseCollider* box : m_attackBoxes) box->SetEnable(false);
	if (m_counterHold)
	{
		// the frozen timeline still writes its frame's hitbox state: keep the attack boxes off while held
		for (BaseCollider* box : m_attackBoxes) box->SetEnable(false);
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
	if (float& slam = SlamRadius(); ImGui::SliderFloat("Slam radius", &slam, 0.2f, 3.0f)) ActorBody::SetRadius(m_slamHitbox, slam);
	ImGui::SliderInt("Slam ring points", &m_slamRingPoints, 4, 48);
	if (ImGui::Button("Test slam ring"))
	{
		// under the slam box where it is now (its reach is the slam's tracking window in its attack file)
		EmitSlamRing(m_slamHitbox->GetCenterPosition());
	}

	ImGui::SeparatorText("Between attacks");
	ImGui::SliderFloat("Attack cooldown (strafe s)", &m_attackCooldownTime, 0.0f, 5.0f);
	ImGui::SliderFloat("Run speed", &m_runSpeed, 0.5f, 12.0f);
	ImGui::SliderFloat("Run-in distance", &m_runInDistance, 0.5f, 5.0f);
	ImGui::SliderFloat("Strafe speed", &m_strafeSpeed, 0.0f, 5.0f);
	ImGui::Checkbox("Flip strafe direction", &m_flipStrafe);

	ImGui::SeparatorText("Counter box (only counter moves hit it, on while attacking)");
	for (size_t i = 0; i < m_body.colliders.size() && i < m_colliders.size(); ++i)
	{
		ActorBody::ColliderDef& counter = m_body.colliders[i];
		if (counter.role != ActorBody::ColliderRole::Counter) continue;
		// UpdateCounterBox pushes these to the box every frame it is on
		ImGui::SliderFloat("Counter box radius", &counter.radius, 0.5f, 3.0f);
		ImGui::SliderFloat("Counter box half height", &counter.halfHeight, 0.0f, 2.0f);
		ImGui::Text("Counter box: %s", m_colliders[i]->IsEnabled() ? "on" : "off");
		break;
	}
	ImGui::SeparatorText("Stagger");
	// read-only: the gauge is an attribute, and only the Status resolver writes attributes (Q-06)
	ImGui::Text("Points %.0f / %.0f", m_attributes.Value(m_staggerSlot), m_attributes.Value(m_staggerMaxSlot));
	ImGui::SliderFloat("Flinch seconds", &m_reactions.flinchSeconds, 0.05f, 1.0f);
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
		// the body's capsules on a bone that get hit (the file's "hurt" colliders)
		auto isHurtbox = [](const ActorBody::ColliderDef& def) { return def.role == ActorBody::ColliderRole::Hurt && !def.sphere && !def.onLimb; };
		for (size_t i = 0; i < m_body.colliders.size() && i < m_colliders.size(); ++i)
		{
			ActorBody::ColliderDef& def = m_body.colliders[i];
			if (!isHurtbox(def)) continue;
			CapsuleCollider* box = static_cast<CapsuleCollider*>(m_colliders[i]);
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
					box->SetRadius(def.radius);
					box->SetHalfHeight(def.halfHeight);
					box->SetCenterOffset(def.offset);
					box->SetLocalAxis(def.axis);
				}
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
		// Copies them as collider lines of the actor file, ready to paste over the same lines in its "colliders"
		if (ImGui::Button("Copy hurtbox values"))
		{
			std::string table;
			for (const ActorBody::ColliderDef& def : m_body.colliders)
			{
				if (!isHurtbox(def)) continue;
				char line[384];
				sprintf_s(line, "      { \"id\": \"%s\", \"shape\": \"capsule\", \"role\": \"hurt\", \"enabled\": %s, \"radius\": %.2f, \"bone\": \"%s\", \"halfHeight\": %.2f, "
					"\"axis\": [%.2f, %.2f, %.2f], \"offset\": [%.1f, %.1f, %.1f] },\n",
					def.id.c_str(), def.enabled ? "true" : "false", def.radius, def.bone.c_str(), def.halfHeight, def.axis.x, def.axis.y, def.axis.z,
					def.offset.x, def.offset.y, def.offset.z);
				table += line;
			}
			ImGui::SetClipboardText(table.c_str());
		}
		ImGui::TreePop();
	}
}

void Enemy::SetupMaterial(ID3D11Device* device)
{
	// R09: every slot's shading model and parameters come from the material file (Game/Assets/Materials/);
	// the maps it names are the Mixamo bear's own (side-car PNGs, the cooked .model keeps only the diffuse)
	const std::wstring shader = Debug::ToWideString(m_body.vertexShader.c_str());
	ApplyMaterialSet(device, *m_mesh, *m_materials, shader.c_str());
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
				if (ActorBody::PassesThrough(m_colliders, m_body.colliders, info.owner, *otherAttacker)) continue;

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
	// its colliders from the actor file, in file order (the hit checks walk them in it): the hurtboxes (one capsule per
	// body part, tuned with F1 -> Enemy -> Hurtboxes while the debug draw is on), the attack boxes its attack files
	// turn on, the counter box (on only while it attacks, UpdateCounterBox)
	m_colliders = ActorBody::BuildColliders(*m_collider, *m_skeleton, m_body.colliders);
	for (size_t i = 0; i < m_body.colliders.size(); ++i)
	{
		const ActorBody::ColliderDef& def = m_body.colliders[i];
		if (def.role != ActorBody::ColliderRole::Attack) continue;
		m_attackBoxes.push_back(m_colliders[i]);
		if (def.id == kSlamRingBox) { m_slamHitbox = m_colliders[i]; m_slamIndex = (int)i; }
	}
	m_attackBoxWasOn.assign(m_attackBoxes.size(), false);
}

float& Enemy::SlamRadius()
{
	// Load refuses a body without the slam box, so the index is always set once the enemy runs
	assert(m_slamIndex >= 0 && m_slamIndex < (int)m_body.colliders.size());
	return m_body.colliders[m_slamIndex].radius;
}

void Enemy::SetupAnimation()
{
	m_skeleton->BindMesh(m_mesh->GetMeshData());
	m_timeline_playlist->AddTimeline(new EnemyIdleTimeline(m_animator), "idle");
	m_timeline_playlist->AddTimeline(new OneShotTimeline(m_animator, "monster_death"), "death");
	m_timeline_playlist->AddTimeline(new EnemyHurtTimeline(m_animator, m_reactions.hurtBendFrames,
		[this](float t) { ApplyModelBend(t, HitReaction::Kind::Hurt); },
		[this] { m_skeleton->ClearBoneOffsets(); }),
		"hurt");
	m_timeline_playlist->AddTimeline(new EnemyCounterHurtTimeline(m_animator, m_reactions.counteredBendFrames,
		[this](float t) { ApplyModelBend(t, HitReaction::Kind::Countered); },
		[this] { m_skeleton->ClearBoneOffsets();}),
		"countered"
	);

	// The attacks are data: its timeline files (ActorTimelines). A hitbox track names one of its attack colliders by
	// its id in the actor file; a tracking track names a registered motion, which moves this body (MotionOwner) with
	// the window's own numbers. Both bound by name, so a file can name only what the actor file and the registry hold.
	TimelineFile::Bindings& bindings = m_attackBindings;
	bindings.animator = m_animator;
	for (size_t i = 0; i < m_body.colliders.size(); ++i)
		if (m_body.colliders[i].role == ActorBody::ColliderRole::Attack) bindings.hitboxes.push_back({ m_body.colliders[i].id, m_colliders[i] });
	bindings.motions = this;
	bindings.vfx = [this](const std::string& effect, float offsetY, float scale)
		{
			if (m_vfx != nullptr) m_vfx->Play(effect, VfxLibrary::AtFeet(*this, offsetY, scale));
		};
	std::vector<AttackHits::Attack>& attacks = m_attacks;
	for (const std::string& name : m_attackNames)
	{
		TimelineFile::Doc doc;
		AttackFile file;
		file.path = ActorTimelines::PathOf(m_actorId, name);
		std::error_code ec;
		file.stamp = std::filesystem::last_write_time(file.path, ec); // read before the file: a save while loading is seen next check
		Timeline* timeline = TimelineFile::Load(file.path, bindings, doc);
		const bool refused = timeline == nullptr;
		if (refused)
		{
			// a one-frame stand-in, so a pick of this attack ends its Attacking state at once instead of waiting forever
			timeline = new Timeline(1);
			timeline->isLooping = false;
			Debug::Log(L"Enemy: the attack \"" + Debug::ToWideString(name.c_str()) + L"\" is skipped (its timeline file was refused)\n");
		}
		m_timeline_playlist->AddTimeline(timeline, name);
		if (refused) m_refusedAttacks.push_back(name);
		attacks.push_back({ name, timeline, refused ? std::vector<AttackHits::Hit>{} : AttackHits::HitsOf(doc), refused });
		if (!refused) file.doc = doc;
		m_attackFiles.push_back(file);
	}

	m_directorEventNames = EnemyAttackEvents::Attach(EnemyAttackEvents::kPath, m_actorId, attacks,
		[this](const char* id, const std::string& name) { PostToDirector(id, name); });
	m_directorEventNames.push_back({ "EnemyRoar", "" });
	for (const AttackHits::Attack& a : attacks) m_directorEventNames.push_back({ "EnemyAttackEnded", a.timeline });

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
			if (m_repeatAttack >= 0) m_pendingAttack = m_attackNames[m_repeatAttack].c_str(); // after the pick: same rng stream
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
			if (m_repeatAttack >= 0) m_pendingAttack = m_attackNames[m_repeatAttack].c_str(); // after the pick: the cycle goes on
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

	// PhaseBreak: the hurt clip up to its hold frame, then held until the scene's roar; out once its HP is back
	StateNode<State> phaseBreak(L"PhaseBreak");
	phaseBreak.SetOnEnter([this]
		{
			m_target = nullptr;
			ReleaseFuryHold();
			m_timeline_playlist->Play("hurt", true);
		});
	phaseBreak.SetOnUpdate([this](float)
		{
			if (m_timeline_playlist->IsCurrent("hurt") && !m_timeline_playlist->IsFrozen() && m_timeline_playlist->CurrentFrame() >= kPhaseBreakHoldFrame)
				m_timeline_playlist->Freeze(kHeldForever);
		});
	phaseBreak.AddTransition(State::Strafing, [this] { return !IsDead() && m_target != nullptr; });

	m_stateMachine->AddState(State::Idle, idle);
	m_stateMachine->AddState(State::Strafing, strafing);
	m_stateMachine->AddState(State::Approaching, approaching);
	m_stateMachine->AddState(State::Roaring, roaring);
	m_stateMachine->AddState(State::Attacking, attacking);
	m_stateMachine->AddState(State::Hurt, hurt);
	m_stateMachine->AddState(State::Dead, dead);
	m_stateMachine->AddState(State::Countered, countered);
	m_stateMachine->AddState(State::PhaseBreak, phaseBreak);

	m_stateMachine->AddAnyTransition(State::Dead, [this]
		{
			return IsDead() && m_phase >= kPhases;
		}
	);
	m_stateMachine->AddAnyTransition(State::PhaseBreak, [this] { return AtPhaseLine(); });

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

// A hitbox switching ON starts a new hit. Without this the whole combo shares one attackId,
// and the player's "same attack, ignored" check lets only the first hit of a combo land.
// On only while attacking: that's the only time a counter can land (see the Counter check in SetupCollider).
// Placed here, not in the collider's own update, so it's in place on the frame it turns on.
void Enemy::UpdateCounterBox()
{
	bool on = m_stateMachine->GetCurrentState() == State::Attacking && !IsDead();
	for (size_t i = 0; i < m_body.colliders.size() && i < m_colliders.size(); ++i)
	{
		const ActorBody::ColliderDef& def = m_body.colliders[i];
		if (def.role != ActorBody::ColliderRole::Counter) continue;
		BaseCollider* box = m_colliders[i];
		box->SetEnable(on);
		if (!on) continue;
		ActorBody::SetRadius(box, def.radius);
		if (box->GetShape() == ColliderShape::Capsule) static_cast<CapsuleCollider*>(box)->SetHalfHeight(def.halfHeight);
		// the Collider component's pass ran before this frame's pose and skipped the box while it was off: run its own
		// placement now (bone, limb or between, whatever the file says), with the size just set, before the hit checks
		box->Update(0.0f);
	}
}

void Enemy::UpdateAttackIds()
{
	for (size_t i = 0; i < m_attackBoxes.size(); ++i)
	{
		BaseCollider* box = m_attackBoxes[i];
		bool on = box->IsEnabled();
		if (on && !m_attackBoxWasOn[i])
		{
			++m_actionStatus.attackId;
			// The Collider component ran BEFORE the timeline switched this box on, so its center is still old
			// (the slam's is still 0,0,0). Move it to the bone now, before DemoScene checks the hits.
			box->Update(0.0f);
			if (box == m_slamHitbox) EmitSlamRing(m_slamHitbox->GetCenterPosition());
		}
		m_attackBoxWasOn[i] = on;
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
	// the slam box first (found by its id): it holds both hands while it is open; else the open attack box
	if (m_slamHitbox != nullptr && m_slamHitbox->IsEnabled()) { out = m_slamHitbox->GetCenterPosition(); return true; }
	for (const BaseCollider* box : m_attackBoxes)
		if (box->IsEnabled()) { out = box->GetCenterPosition(); return true; }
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
void Enemy::PlayPhaseRoar() { m_timeline_playlist->Unfreeze(); m_timeline_playlist->Play("roar_once", true); }
void Enemy::StartNextPhase() { ++m_phase; m_attackCooldown = m_attackCooldownTime; m_timeline_playlist->Unfreeze(); }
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
		edge.position = { center.x + dx * SlamRadius(), groundY, center.z + dz * SlamRadius() };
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
	const int count = (int)m_attackNames.size();
	m_repeatAttack = m_repeatAttack + 1 < count ? m_repeatAttack + 1 : -1;
	if (m_repeatAttack < 0) { Debug::Log(L"Enemy: repeat attack off (it picks its attacks again)\n"); return; }
	const std::string next = m_repeatAttack + 1 < count ? m_attackNames[m_repeatAttack + 1] : std::string("off");
	Debug::Log(L"Enemy: repeat attack \"" + Debug::ToWideString(m_attackNames[m_repeatAttack].c_str()) + L"\": every attack is this one (" +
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

// The same load as at start (the file's check against the names this enemy offers), then the Director's beats.
// A refused file: the attack keeps the timeline it plays now.
void Enemy::ReloadAttack(size_t index)
{
	AttackFile& file = m_attackFiles[index];
	const std::string name = m_attackNames[index];
	const std::wstring wname = Debug::ToWideString(name.c_str());
	TimelineFile::Doc doc;
	Timeline* timeline = TimelineFile::Load(file.path, m_attackBindings, doc);
	if (timeline == nullptr)
	{
		Debug::Log(L"Enemy: the changed \"" + wname + L"\" file is refused (problems above), the attack keeps the timeline it had\n");
		return;
	}
	std::vector<AttackHits::Attack> attacks = m_attacks;
	attacks[index] = { name, timeline, AttackHits::HitsOf(doc), false };
	EnemyAttackEvents::Attach(EnemyAttackEvents::kPath, m_actorId, attacks, [this](const char* id, const std::string& n) { PostToDirector(id, n); }, name);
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
		if (name != m_attackNames[i] || file.reloaded == nullptr) continue;
		if (!m_timeline_playlist->Replace(name, file.reloaded)) { file.reloaded = nullptr; return; } // deleted, logged by the playlist
		m_attacks[i].target = file.reloaded;
		m_attacks[i].hits = AttackHits::HitsOf(file.reloadedDoc);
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
	float t = m_flinchTime / m_reactions.flinchSeconds;
	if (t >= 1.0f)
	{
		m_flinchTime = -1.0f;
		// ONLY the reaction's bones: the neck twist may still be on
		m_skeleton->RemoveBoneOffset(m_bendBoneName);
		m_skeleton->RemoveBoneOffset(m_twistBoneName);
		m_skeleton->RemoveBoneOffset(m_headBoneName);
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
	// the stagger rises to full over its first frames (a push, not a pose that is just there); the others snap in.
	// Then ease-out: settle back to neutral
	const float rise = kind == HitReaction::Kind::Hurt && m_reactions.hurtBendFrames > 0
		? (float)m_reactions.hurtBendRiseFrames / (float)m_reactions.hurtBendFrames : 0.0f;
	const float settle = progress < rise ? 0.0f : (progress - rise) / (1.0f - rise);
	float easedOut = progress < rise ? progress / rise : (1.0f - settle) * (1.0f - settle);
	const int k = (int)kind;

	// tip the spine's top the way the blow carries it: the world axis up x push, brought into the space the offset
	// rotates in (the bone's parent), so it leans away from the hit whatever the clip's pose
	const DirectX::XMVECTOR worldAxis = DirectX::XMVectorSet(lean.push.z, 0.0f, -lean.push.x, 0.0f);
	if (DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(worldAxis)) < FLT_EPSILON) return;
	const DirectX::XMVECTOR worldUp = DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
	// a world axis turned by `degrees`, as a rotation in the bone's parent space (the space its offset rotates in)
	auto turn = [&](const std::string& bone, DirectX::XMVECTOR axisWorld, float degrees)
	{
		const DirectX::XMMATRIX toParent = DirectX::XMMatrixInverse(nullptr, m_skeleton->GetParentWorldTransform(bone));
		const DirectX::XMVECTOR axis = DirectX::XMVector3Normalize(DirectX::XMVector3TransformNormal(axisWorld, toParent));
		return DirectX::XMQuaternionRotationAxis(axis, DirectX::XMConvertToRadians(degrees * easedOut));
	};
	auto set = [&](const std::string& bone, DirectX::XMVECTOR quat)
	{
		BoneTransform offset{};
		offset.position = { 0.0f, 0.0f, 0.0f };
		offset.scale = { 1.0f, 1.0f, 1.0f };
		DirectX::XMStoreFloat4(&offset.rotation, quat);
		m_skeleton->SetBoneOffset(bone, offset);
	};

	set(m_bendBoneName, turn(m_bendBoneName, worldAxis, lean.degrees[k]));
	// turning about +y takes +z toward +x, the body's LEFT: a push toward its right (towardRight > 0) turns it the
	// other way, so the face and shoulders go with the blow
	// the chest turns with a side blow only (towardRight is ~0 for a straight one)
	set(m_twistBoneName, turn(m_twistBoneName, worldUp, -lean.twistDegrees[k] * lean.towardRight));
	// the head: turned away by the side share, its chin tipped the way of the push by the front / back share
	set(m_headBoneName, DirectX::XMQuaternionMultiply(
		turn(m_headBoneName, worldAxis, lean.headDegrees[k] * fabsf(lean.towardBack)),
		turn(m_headBoneName, worldUp, -lean.headDegrees[k] * lean.towardRight)));
}

const char* Enemy::StateName() const
{
	static const char* kNames[] = { "Idle", "Strafing", "Approaching", "Roaring", "Attacking", "Hurt", "Countered", "Dead", "PhaseBreak" }; // State order
	return kNames[(int)m_stateMachine->GetCurrentState()];
}

// The Status resolver's verdict on last tick's hits (D-03: the verdict enters no state; the enemy's own transitions
// read the flags set here). Same tick order as before S2a: the hit lambda used to set these flags while the hits
// were checked, and the state machine read them on the next update; now the board carries them there.
void Enemy::ReadVerdicts()
{
	m_events.BeginTick();
	if (const Event* damaged = m_events.Find(StatusResolver::kDamaged))
		Debug::Log(L"Enemy : HP " + std::to_wstring((int)m_attributes.Value(m_hpSlot)) + L"/" + std::to_wstring((int)m_attributes.Max(m_hpSlot)) +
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