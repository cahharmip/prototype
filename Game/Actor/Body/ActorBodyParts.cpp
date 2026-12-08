#include "ActorBody.h"
#include "BodyMotor.h"
#include "../Runtime/Actor.h"
#include "../../Scene/StatusResolver.h"
#include "../../Timeline/ActorTimelines.h"
#include "../../../Engine/Component/Animator.h"
#include "../../../Engine/Component/Collider.h"
#include "../../../Engine/Component/MeshRenderer.h"
#include "../../../Engine/Component/Skeleton.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../../Engine/Library/imgui/imgui.h"
#include "../../../Engine/Library/nlohmann/json.hpp"
#include "../../GameObject/HitMotion.h"
#include "../../GameObject/ArenaMover.h"
#include <algorithm>
#include <cassert>
#include <cfloat>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace
{
	const char* kBodySignals[] = { "Down", "PhaseLeft", "CounterReleased" };

	HitReaction::Kind ReactionKind(const std::string& name)
	{
		for (int kind = 0; kind < (int)HitReaction::Kind::Count; ++kind)
			if (name == HitReaction::KindName((HitReaction::Kind)kind)) return (HitReaction::Kind)kind;
		return HitReaction::Kind::Hurt;
	}

	nlohmann::json ReadJson(const std::string& actorFile)
	{
		std::ifstream file(actorFile, std::ios::binary);
		std::stringstream text;
		if (file) text << file.rdbuf();
		return nlohmann::json::parse(text.str(), nullptr, false);
	}

	void ReadTimelines(const nlohmann::json& root, std::vector<std::string>& states, std::vector<std::pair<std::string, std::string>>& held,
		std::vector<std::string>& problems)
	{
		if (!root.is_object() || !root.contains("timelines")) return;
		const nlohmann::json& section = root["timelines"];
		const auto list = section.find("states");
		if (!section.is_object() || list == section.end() || !list->is_array()) { problems.push_back("timelines: \"states\" must be a list of timeline names"); return; }
		for (const nlohmann::json& name : *list)
		{
			if (name.is_string() && !name.get<std::string>().empty()) states.push_back(name.get<std::string>());
			else problems.push_back("timelines.states: every entry must be a timeline name");
		}
		const auto holds = section.find("held");
		if (holds == section.end()) return;
		if (!holds->is_array()) { problems.push_back("timelines: \"held\" must be a list"); return; }
		for (const nlohmann::json& entry : *holds)
		{
			const auto id = entry.find("id"), from = entry.find("from");
			if (!entry.is_object() || id == entry.end() || from == entry.end() || !id->is_string() || !from->is_string())
			{
				problems.push_back("timelines.held: every entry is { \"id\": name, \"from\": a state timeline }");
				continue;
			}
			if (std::find(states.begin(), states.end(), from->get<std::string>()) == states.end())
				problems.push_back("timelines.held (" + id->get<std::string>() + "): \"" + from->get<std::string>() + "\" is not one of its state timelines");
			held.push_back({ id->get<std::string>(), from->get<std::string>() });
		}
	}

	std::vector<std::string> StatesOf(const std::string& actorFile)
	{
		std::vector<std::string> states, problems;
		std::vector<std::pair<std::string, std::string>> held;
		ReadTimelines(ReadJson(actorFile), states, held, problems);
		return states;
	}
}

std::vector<std::string> ActorBody::AttackNamesOf(const std::string& actorId, const std::string& actorFile)
{
	return AttackSet::NamesOf(actorId, StatesOf(actorFile));
}

void ActorBody::LoadParts(const std::string& actorFile, std::vector<std::string>& problems)
{
	m_actorFile = actorFile;
	const nlohmann::json root = ReadJson(actorFile);
	const std::string actorId = root.is_object() && root.contains("id") && root["id"].is_string() ? root["id"].get<std::string>() : std::string();

	if (root.is_object() && root.contains("groundSlam")) AddComponent<GroundSlam>()->Read(actorFile);
	if (GroundSlam* groundSlam = GetComponent<GroundSlam>())
	{
		const std::string& box = groundSlam->GetTuning().box;
		auto slam = std::find_if(m_def.colliders.begin(), m_def.colliders.end(), [&box](const ColliderDef& c) { return c.id == box; });
		if (slam == m_def.colliders.end()) problems.push_back("groundSlam: no collider \"" + box + "\" in body.colliders (the slam is where it opens)");
		else if (slam->role != ColliderRole::Attack) problems.push_back("groundSlam: the collider \"" + box + "\" must be an attack box (\"role\": \"attack\")");
	}

	ReadTimelines(root, m_stateTimelines, m_heldTimelines, problems);
	for (const std::string& name : m_stateTimelines)
		if (!std::filesystem::exists(ActorTimelines::PathOf(actorId, name)))
			problems.push_back("timelines: its states play \"" + name + "\", there is no " + ActorTimelines::PathOf(actorId, name));
	if (!m_stateTimelines.empty())
	{
		m_attackNames = AttackSet::NamesOf(actorId, m_stateTimelines);
		AddComponent<AttackSet>();
	}

	if (root.is_object() && root.contains("controller"))
	{
		m_loadedAi = std::make_unique<EnemyAIController>();
		m_loadedAi->ReadTuning(actorFile);
		std::vector<std::string> picked = EnemyAIController::GetCycleAttacks();
		for (const std::string& name : EnemyAIController::GetRunInAttacks())
			if (std::find(picked.begin(), picked.end(), name) == picked.end()) picked.push_back(name);
		for (const std::string& name : picked)
			if (std::find(m_attackNames.begin(), m_attackNames.end(), name) == m_attackNames.end())
				problems.push_back("controller: it picks the attack \"" + name + "\", there is no " + ActorTimelines::PathOf(actorId, name));
	}

	m_phases.Read(actorFile);
	m_hasTracking = root.is_object() && root.contains("tracking");
	if (m_hasTracking) m_tracking = TargetMoves::ReadTracking(actorFile);
	if (root.is_object() && root.contains("neckTwist")) AddComponent<NeckTwist>()->Read(actorFile);
	m_freezes->Read(actorFile);
	m_hasReactions = root.is_object() && root.contains("reactions");
	if (m_hasReactions) m_bodyReactions.Load(actorFile);
}

void ActorBody::AssembleParts()
{
	std::vector<BaseCollider*> attackBoxes;
	for (size_t i = 0; i < m_def.colliders.size() && i < m_colliders.size(); ++i)
	{
		if (m_def.colliders[i].role != ColliderRole::Attack) continue;
		attackBoxes.push_back(m_colliders[i]);
		if (GroundSlam* groundSlam = GetComponent<GroundSlam>(); groundSlam != nullptr && m_def.colliders[i].id == groundSlam->GetTuning().box) { m_slamHitbox = m_colliders[i]; m_slamIndex = (int)i; }
	}
	m_attackBoxes.Set(std::move(attackBoxes));
	if (m_stateTimelines.empty()) return;

	m_timelineBindings = GetFileBindings();
	m_timelineBindings.reactions.names = ActorTimelines::GetReactionNames();
	m_timelineBindings.reactions.frames = [this](const std::string& reaction) { return m_bodyReactions.ClipFrames(ReactionKind(reaction)); };
	m_timelineBindings.reactions.apply = [this](const std::string& reaction, float progress) { m_bodyReactions.ApplyClip(*m_skeleton, ReactionKind(reaction), progress); };
	m_timelineBindings.reactions.clear = [this] { m_skeleton->ClearBoneOffsets(); };
	for (const std::string& name : m_stateTimelines) m_playlist->AddTimeline(LoadStateTimeline(name), name);

	const std::string actorId = m_actor != nullptr ? m_actor->GetId() : std::string();
	AttackSet* attackSet = GetComponent<AttackSet>();
	attackSet->Load(actorId, m_attackNames, m_timelineBindings, *m_playlist, [this](const char* id, const std::string& name) { PostToDirector(id, name); });
	m_directorEventNames = attackSet->GetStepNames();
	m_directorEventNames.push_back({ "EnemyRoar", "" });
	for (const std::string& name : attackSet->GetNames()) m_directorEventNames.push_back({ "EnemyAttackEnded", name });

	for (const auto& [id, from] : m_heldTimelines)
	{
		Timeline* held = LoadStateTimeline(from);
		held->playSpeed = 0.0f;
		m_playlist->AddTimeline(held, id);
	}
}

Timeline* ActorBody::LoadStateTimeline(const std::string& name)
{
	const std::string actorId = m_actor != nullptr ? m_actor->GetId() : std::string();
	TimelineFile::Doc doc;
	Timeline* timeline = TimelineFile::Load(ActorTimelines::PathOf(actorId, name), m_timelineBindings, doc);
	if (timeline != nullptr) return timeline;
	Debug::Log(Debug::ToWideString((actorId + ": the timeline \"" + name + "\" is a one-frame stand-in (its file was refused)\n").c_str()));
	timeline = new Timeline(1);
	timeline->isLooping = false;
	return timeline;
}

bool ActorBody::BindParts(std::vector<std::string>& problems)
{
	const size_t before = problems.size();
	if (m_actor == nullptr) return true;
	Actor& actor = *m_actor;
	m_bodySignals.clear();
	for (const char* id : kBodySignals)
	{
		m_bodySignals.push_back(actor.FindSignalDecl(id));
		if (actor.HasAi() && m_bodySignals.back() < 0) problems.push_back(std::string("signals: no \"") + id + "\" (its body posts it for its behavior's rows)");
	}
	if (actor.HasAi())
	{
		actor.GetAi().BindActions(actor.GetInput(), problems);
		actor.SetController([this](Actor& self) { self.GetAi().PressActions(self.GetInput(), self.GetTarget() != nullptr, GetDistanceToTarget()); });
		for (const char* id : { "hp", "stagger", "staggerMax" })
			if (actor.GetStats().Find(id) < 0) problems.push_back(std::string("stats: no \"") + id + "\" (its stagger gauge and HP)");
	}
	if (!actor.GetDamageReactionRules().empty())
	{
		DamageReactions::Body body;
		body.startReaction = [this](HitReaction::Kind kind) { StartReaction(kind); };
		body.startCounterFreeze = [this] { m_freezes->StartCounterFreeze(*m_playlist); };
		body.hasTimeline = [this](const std::string& timeline) { return IsStateTimeline(timeline); };
		body.replay = [this](const std::string& timeline) { m_playlist->Play(timeline, true); };
		body.isDead = [this] { return IsDead(); };
		m_damageReactions.Bind(actor, body, problems);
	}
	return problems.size() == before;
}

void ActorBody::Update(float deltaTime)
{
	const bool getsTimeUnderFury = m_freezes->IsFuryFrozen() && StateParamOn("timeUnderFury");
	const bool attackBoxesOff = StateParamOn("attackBoxesOff");
	GameObject::Update(m_freezes->BodyTime(deltaTime, getsTimeUnderFury));
	UpdateFreezes(getsTimeUnderFury);
	UpdateAttackBoxes(attackBoxesOff);
	UpdateCounterBoxes();
	if (NeckTwist* neck = GetComponent<NeckTwist>()) neck->Update(*m_skeleton, deltaTime);
	ApplyBodyReactions(deltaTime);
}

void ActorBody::UpdateFreezes(bool getsTimeUnderFury)
{
	if (m_freezes->AfterUpdate(*m_playlist, m_attackBoxes.GetBoxes(), getsTimeUnderFury)) EndCounterFreeze();
}

void ActorBody::UpdateAttackBoxes(bool boxesOff)
{
	if (boxesOff)
		for (BaseCollider* box : m_attackBoxes.GetBoxes()) box->SetEnable(false);
	if (m_def.newAttackPerBoxOpening)
		m_attackBoxes.AfterTimeline([this](BaseCollider& box) { if (&box == m_slamHitbox) EmitSlamRing(m_slamHitbox->GetCenterPosition()); });
}

void ActorBody::ReadDamageSignals()
{
	if (m_actor == nullptr || m_actor->GetDamageReactionRules().empty()) return;
	const SignalBoard& board = m_actor->OpenSignals();
	const std::wstring who = Debug::ToWideString(m_actor->GetId().c_str());
	const int hp = m_actor->GetStats().Find(kHpStat);
	if (const Signal* damaged = board.Find(StatusResolver::kDamaged); damaged != nullptr && hp >= 0)
		Debug::Log(who + L" : HP " + std::to_wstring((int)m_actor->GetStats().Value(hp)) + L"/" + std::to_wstring((int)m_actor->GetStats().Max(hp)) +
			L" (-" + std::to_wstring((int)damaged->payload.value) + L")\n");
	if (board.Has(StatusResolver::kDied)) Debug::Log(who + L" : dead\n");
	m_damageReactions.Run(board);
}

void ActorBody::UpdateCounterBoxes()
{
	if (m_actor == nullptr || !m_actor->HasCounterBoxRule()) return;
	SetCounterBoxes(m_colliders, m_def.colliders, !IsDead() && m_actor->CounterBoxOn());
}

void ActorBody::StartReaction(HitReaction::Kind kind)
{
	BodyBlow blow = m_lastBlow;
	if (!m_hasBlow)
	{
		const float yawDegrees = transform->GetRotation().y;
		const float yaw = DirectX::XMConvertToRadians(yawDegrees);
		blow = { { -sinf(yaw), 0.0f, -cosf(yaw) }, yawDegrees };
	}
	m_bodyReactions.Start(blow, kind);
}

void ActorBody::ApplyBodyReactions(float deltaTime)
{
	if (!m_hasReactions) return;
	BodyReactionFrame frame;
	frame.skeleton = m_skeleton;
	frame.deltaTime = deltaTime;
	frame.isHeld = m_freezes->HitStopped(*m_playlist);
	frame.isReactionClipPlaying = StateParamOn("reactionClip");
	m_bodyReactions.Apply(frame);
}

bool ActorBody::StateParamOn(const char* paramId) const
{
	return m_actor != nullptr && m_actor->CurrentParamOn(paramId);
}

bool ActorBody::IsStateTimeline(const std::string& name) const
{
	return std::find(m_stateTimelines.begin(), m_stateTimelines.end(), name) != m_stateTimelines.end();
}

std::string ActorBody::GetAttackTag() const
{
	if (m_actor != nullptr && m_actor->HasAi()) return m_actor->GetId() + "." + m_actor->GetPendingAttack();
	return m_attackTag;
}

void ActorBody::PlayStateTimeline(const std::string& name, bool restart) { m_playlist->Play(name, restart); }

void ActorBody::RunTowardTarget(float deltaTime, float speed)
{
	TurnTowardTarget(m_tracking.degreesPerFrame);
	TargetMoves::MoveForward(*m_motor, speed * deltaTime);
}

void ActorBody::StartStrafe(float side, const std::string& timeline)
{
	if (m_actor != nullptr) m_actor->SetStrafeSide(side);
	m_playlist->Play(timeline);
}

void ActorBody::StrafeStep(float deltaTime, float speed)
{
	GameObject* target = m_actor != nullptr ? m_actor->GetTarget() : nullptr;
	if (target != nullptr) TargetMoves::Orbit(*m_motor, *target, m_actor->GetStrafeSide() * speed * deltaTime);
	TurnTowardTarget(m_tracking.degreesPerFrame);
}

void ActorBody::StartPendingAttack()
{
	m_attackBoxes.NewAttack();
	const std::string& pendingAttack = m_actor->GetPendingAttack();
	if (AttackSet* attackSet = GetComponent<AttackSet>()) attackSet->UseReloaded(pendingAttack);
	m_playlist->Play(pendingAttack);
}

void ActorBody::EndPendingAttack()
{
	PostToDirector("EnemyAttackEnded", m_actor->GetPendingAttack());
}

void ActorBody::EnterPhaseBreak(const std::string& timeline)
{
	if (m_actor != nullptr) m_actor->SetTarget(nullptr);
	EndFuryFreeze();
	m_phases.EnterBreak(*m_playlist, timeline);
}

void ActorBody::HoldPhaseBreakPose(const std::string& timeline) { m_phases.HoldBreakPose(*m_playlist, timeline); }
bool ActorBody::IsTimelineFinished() const { return m_playlist->IsCurrentFinished(); }
void ActorBody::PlayCutsceneTimeline(const std::string& name, bool letGo) { m_phases.PlayCutsceneClip(*m_playlist, name, letGo); }
void ActorBody::EmitLandingDust() { EmitSlamRing(transform->GetPosition()); }

void ActorBody::StartNextPhase()
{
	m_phases.StartNext(*m_playlist);
	if (m_actor != nullptr && m_actor->HasAi()) m_actor->GetAi().RestartCooldown();
}

void ActorBody::EndCounterFreeze()
{
	if (!m_freezes->EndCounterFreeze(*m_playlist)) return;
	if (!IsDead()) m_counterReleased = true;
}

void ActorBody::FreezeForFury() { m_freezes->FreezeForFury(*m_playlist); }
void ActorBody::EndFuryFreeze() { m_freezes->EndFuryFreeze(*m_playlist); }

void ActorBody::CycleRepeatAttack()
{
	AttackSet* attackSet = GetComponent<AttackSet>();
	if (m_actor != nullptr && m_actor->HasAi() && attackSet != nullptr) m_actor->GetAi().SetRepeatAttack(attackSet->CycleRepeat());
}

void ActorBody::EmitSlamRing(DirectX::XMFLOAT3 center)
{
	const GroundSlam* groundSlam = GetComponent<GroundSlam>();
	if (groundSlam == nullptr || !groundSlam->IsOn()) return;
	if (m_actor != nullptr) m_actor->PostToDirector(groundSlam->Landed(center, transform->GetPosition().y, GetSlamRadius(), this));
}

float& ActorBody::GetSlamRadius()
{
	assert(m_slamIndex >= 0 && m_slamIndex < (int)m_def.colliders.size());
	return m_def.colliders[m_slamIndex].radius;
}

void ActorBody::PostToDirector(const char* id, const std::string& name)
{
	if (m_actor == nullptr) return;
	Signal e;
	e.id = id;
	e.lifetime = SignalLifetime::Tick;
	e.clock = DurationClock::World;
	e.payload.source = this;
	e.payload.other = m_actor->GetTarget();
	e.payload.position = transform->GetPosition();
	e.payload.name = name;
	m_actor->PostToDirector(e);
}

void ActorBody::TurnTowardTarget(float maxDegrees, float yawOffset)
{
	GameObject* target = m_actor != nullptr ? m_actor->GetTarget() : nullptr;
	if (target != nullptr) TargetMoves::TurnToward(*m_motor, *target, maxDegrees, yawOffset);
}

float ActorBody::GetDistanceToTarget() const
{
	GameObject* target = m_actor != nullptr ? m_actor->GetTarget() : nullptr;
	return target != nullptr ? TargetMoves::Distance(*m_motor, *target) : FLT_MAX;
}

void ActorBody::DrawTuningUI()
{
	if (m_actor != nullptr && m_actor->HasAi())
	{
		EnemyAIController::Tuning& aiTuning = m_actor->GetAi().GetTuning();
		ImGui::SeparatorText("Attacks");
		const char* attackItems[] = { "cycle", "swipe", "pattern 1 (punch, hook, thrust)", "pattern 2 (punch, hook, swipe)", "pattern 3 (sequence + slam)" };
		int forced = aiTuning.forcedAttack + 1;
		if (ImGui::Combo("Next attack", &forced, attackItems, IM_ARRAYSIZE(attackItems))) aiTuning.forcedAttack = forced - 1;
	}
	if (m_slamHitbox != nullptr && ImGui::Button("Test slam ring"))
	{
		EmitSlamRing(m_slamHitbox->GetCenterPosition());
	}
	for (size_t i = 0; i < m_def.colliders.size() && i < m_colliders.size(); ++i)
		if (m_def.colliders[i].role == ColliderRole::Counter)
		{
			ImGui::Text("Counter box: %s", m_colliders[i]->IsEnabled() ? "on" : "off");
			break;
		}
	if (m_actor != nullptr && m_actor->GetStats().Find("stagger") >= 0 && m_actor->GetStats().Find("staggerMax") >= 0)
	{
		ImGui::SeparatorText("Stagger");
		ImGui::Text("Points %.0f / %.0f", m_actor->GetStats().Value(m_actor->GetStats().Find("stagger")), m_actor->GetStats().Value(m_actor->GetStats().Find("staggerMax")));
	}
	if (m_hasReactions)
	{
		m_bodyReactions.DrawTuningUI();
		if (ImGui::Button("Test flinch")) StartReaction(HitReaction::Kind::Flinch);
	}
}

const char* ActorBody::GetHeadlessStateName() const
{
	const StateDef* state = m_actor != nullptr ? m_actor->GetCurrentState() : nullptr;
	return state != nullptr ? state->name.c_str() : "Idle";
}

int ActorBody::GetHeadlessHp() const { return m_actor != nullptr ? (int)m_actor->GetStats().ValueOr(kHpStat, 0.0f) : 0; }
int ActorBody::GetHeadlessStagger() const { return m_actor != nullptr ? (int)m_actor->GetStats().ValueOr("stagger", 0.0f) : 0; }
float ActorBody::GetHeadlessFrame() const { return m_playlist->CurrentFrame(); }

std::vector<std::string> ActorBody::GetRefusedAttacks()
{
	const AttackSet* attackSet = GetComponent<AttackSet>();
	return attackSet != nullptr ? attackSet->GetRefused() : std::vector<std::string>{};
}

int ActorBody::GetRepeatAttackKey()
{
	const AttackSet* attackSet = GetComponent<AttackSet>();
	return attackSet != nullptr ? attackSet->GetRepeatKey() : -1;
}

void ActorBody::KeepHeadTwist()
{
	if (NeckTwist* neck = GetComponent<NeckTwist>()) neck->Keep();
}

void ActorBody::TwistHead(float degrees)
{
	if (NeckTwist* neck = GetComponent<NeckTwist>()) neck->Twist(degrees);
}
