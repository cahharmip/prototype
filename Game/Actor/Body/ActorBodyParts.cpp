// ActorBody's parts beyond the body section: each switched on by its own section of the actor file (the enemy's file
// has them, the player's has none), so one body class carries every actor. See the class comment in ActorBody.h.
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
#include "../../../Engine/Core/ParticleSystem.h"
#include "../../../Engine/Library/imgui/imgui.h"
#include "../../../Engine/Library/nlohmann/json.hpp"
#include "../../GameObject/HitMotion.h"
#include "../../GameObject/StageMover.h"
#include <algorithm>
#include <cassert>
#include <cfloat>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace
{
	// what its body posts on its own board every tick it holds, when its file declares the event (tick lifetime):
	// its behavior's rows read them
	const char* kBodyEvents[] = { "Down", "PhaseLeft", "CounterReleased" };

	// a bodyReaction track's word -> the reaction kind (the track check already holds it to ActorTimelines::ReactionNames)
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

	// the actor file's "timelines": { "states": [names], "held": [ { "id": name, "from": a state timeline } ] }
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

	// its "groundSlam" names the attack box whose opening is the slam (the ring is as wide as that box)
	m_groundSlam.Read(actorFile);
	if (m_groundSlam.IsOn())
	{
		const std::string& box = m_groundSlam.GetTuning().box;
		auto slam = std::find_if(m_def.colliders.begin(), m_def.colliders.end(), [&box](const ColliderDef& c) { return c.id == box; });
		if (slam == m_def.colliders.end()) problems.push_back("groundSlam: no collider \"" + box + "\" in body.colliders (the slam is where it opens)");
		else if (slam->role != ColliderRole::Attack) problems.push_back("groundSlam: the collider \"" + box + "\" must be an attack box (\"role\": \"attack\")");
	}

	// the timelines its states play must be there (a state that plays nothing would hold its last pose for ever); its
	// attacks are the other files in its timeline folder
	ReadTimelines(root, m_stateTimelines, m_heldTimelines, problems);
	for (const std::string& name : m_stateTimelines)
		if (!std::filesystem::exists(ActorTimelines::PathOf(actorId, name)))
			problems.push_back("timelines: its states play \"" + name + "\", there is no " + ActorTimelines::PathOf(actorId, name));
	if (!m_stateTimelines.empty()) m_attackNames = AttackSet::NamesOf(actorId, m_stateTimelines);

	// its AI: the attacks it picks by name must be among them, or a pick would play nothing
	if (root.is_object() && root.contains("controller"))
	{
		m_controller = std::make_unique<EnemyAIController>();
		m_controller->ReadTuning(actorFile);
		std::vector<std::string> picked = EnemyAIController::CycleAttacks();
		for (const std::string& name : EnemyAIController::RunInAttacks())
			if (std::find(picked.begin(), picked.end(), name) == picked.end()) picked.push_back(name);
		for (const std::string& name : picked)
			if (std::find(m_attackNames.begin(), m_attackNames.end(), name) == m_attackNames.end())
				problems.push_back("controller: it picks the attack \"" + name + "\", there is no " + ActorTimelines::PathOf(actorId, name));
	}

	m_phases.Read(actorFile);
	m_hasTracking = root.is_object() && root.contains("tracking");
	if (m_hasTracking) m_tracking = TargetMoves::ReadTracking(actorFile);
	m_neck.Read(actorFile);
	m_holds.Read(actorFile);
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
		if (m_groundSlam.IsOn() && m_def.colliders[i].id == m_groundSlam.GetTuning().box) { m_slamHitbox = m_colliders[i]; m_slamIndex = (int)i; }
	}
	m_attackBoxes.Set(std::move(attackBoxes));
	if (m_stateTimelines.empty()) return;

	// Every timeline is a file in its folder (ActorTimelines), bound by name to what this body offers: its attack
	// colliders, its motions, its vfx, and its body reactions (BodyReactionSet) by kind
	m_timelineBindings = FileBindings();
	m_timelineBindings.reactions.names = ActorTimelines::ReactionNames();
	m_timelineBindings.reactions.frames = [this](const std::string& reaction) { return m_bodyReactions.ClipFrames(ReactionKind(reaction)); };
	m_timelineBindings.reactions.apply = [this](const std::string& reaction, float progress) { m_bodyReactions.ApplyClip(*m_skeleton, ReactionKind(reaction), progress); };
	m_timelineBindings.reactions.clear = [this] { m_skeleton->ClearBoneOffsets(); };
	for (const std::string& name : m_stateTimelines) m_playlist->AddTimeline(LoadStateTimeline(name), name);

	const std::string actorId = m_actor != nullptr ? m_actor->id : std::string();
	m_attackSet.Load(actorId, m_attackNames, m_timelineBindings, *m_playlist, [this](const char* id, const std::string& name) { PostToDirector(id, name); });
	m_directorEventNames = m_attackSet.BeatNames();
	m_directorEventNames.push_back({ "EnemyRoar", "" });
	for (const std::string& name : m_attackSet.Names()) m_directorEventNames.push_back({ "EnemyAttackEnded", name });

	// a held timeline: a state timeline frozen on its first frame (the intro's hold)
	for (const auto& [id, from] : m_heldTimelines)
	{
		Timeline* held = LoadStateTimeline(from);
		held->playSpeed = 0.0f;
		m_playlist->AddTimeline(held, id);
	}
}

Timeline* ActorBody::LoadStateTimeline(const std::string& name)
{
	const std::string actorId = m_actor != nullptr ? m_actor->id : std::string();
	TimelineFile::Doc doc;
	Timeline* timeline = TimelineFile::Load(ActorTimelines::PathOf(actorId, name), m_timelineBindings, doc);
	if (timeline != nullptr) return timeline;
	// a one-frame stand-in (the file's problems are already logged), so the state that plays it still ends
	Debug::Log(Debug::ToWideString((actorId + ": the timeline \"" + name + "\" is a one-frame stand-in (its file was refused)\n").c_str()));
	timeline = new Timeline(1);
	timeline->isLooping = false;
	return timeline;
}

bool ActorBody::BindParts(std::vector<std::string>& problems)
{
	const size_t before = problems.size();
	if (m_actor == nullptr) return true;
	ActorRuntime& actor = *m_actor;
	m_bodyEvents.clear();
	for (const char* id : kBodyEvents)
	{
		m_bodyEvents.push_back(actor.FindEventDecl(id));
		if (m_controller != nullptr && m_bodyEvents.back() < 0) problems.push_back(std::string("events: no \"") + id + "\" (its body posts it for its behavior's rows)");
	}
	if (m_controller != nullptr)
	{
		m_controller->BindActions(actor.input, problems);
		// its AI presses its input actions every tick, before its behavior
		actor.controller = [this](ActorRuntime& self) { m_controller->PressActions(self.input, m_target != nullptr, DistanceToTarget()); };
		// its gauge and the headless log read these stats
		for (const char* id : { "hp", "stagger", "staggerMax" })
			if (actor.stats.Find(id) < 0) problems.push_back(std::string("stats: no \"") + id + "\" (its stagger gauge and HP)");
	}
	if (!actor.verdictReactions.empty())
	{
		VerdictReactions::Body body;
		body.startReaction = [this](HitReaction::Kind kind) { StartReaction(kind); };
		body.startCounterHold = [this] { m_holds.StartCounterHold(*m_playlist); };
		body.hasTimeline = [this](const std::string& timeline) { return IsStateTimeline(timeline); }; // loaded later, at Assemble
		body.replay = [this](const std::string& timeline) { m_playlist->Play(timeline, true); };
		body.isDead = [this] { return IsDead(); };
		m_verdictReactions.Bind(actor, body, problems);
	}
	return problems.size() == before;
}

void ActorBody::Update(float deltaTime)
{
	// the verdicts were posted on its actor's board after its behavior ran last tick: a body that reacts to them reads
	// them first (they are used up when its behavior's tick ends)
	if (m_actor != nullptr && !m_actor->verdictReactions.empty()) ReadVerdicts();
	// read before its behavior ticks: the state it starts this update in. Under a Fury hold its parts get no time
	// (no strafe, no run-in, no cooldown) unless its state takes time there (its reaction to a Fury strike plays)
	const bool reacting = m_holds.IsFuryHeld() && StateParamOn("timeUnderFury");
	const bool attackBoxesOff = StateParamOn("attackBoxesOff");
	const float bodyTime = m_holds.BodyTime(deltaTime, reacting);
	if (m_def.behaviorInBody) UpdateComponentsInOldOrder(bodyTime);
	else GameObject::Update(bodyTime);
	const bool counterHoldRanOut = m_holds.AfterUpdate(*m_playlist, m_attackBoxes.Boxes(), reacting);
	if (attackBoxesOff)
		for (BaseCollider* box : m_attackBoxes.Boxes()) box->SetEnable(false);
	if (counterHoldRanOut) ReleaseCounterHold();
	// after the timeline switched the boxes this tick, before the hit checks
	if (m_def.newAttackPerBoxOpening)
		m_attackBoxes.AfterTimeline([this](BaseCollider& box) { if (&box == m_slamHitbox) EmitSlamRing(m_slamHitbox->GetCenterPosition()); });
	UpdateCounterBoxes();
	m_neck.Update(*m_skeleton, deltaTime); // after the timeline ran this tick (its tracking keeps the twist); the pose uses it next tick
	if (m_hasReactions) ApplyBodyReactions(deltaTime);
	m_attackSet.Watch();
}

// the old enemy order (its body key "behaviorInBody"): its colliders follow last tick's bones, its behavior ticks
// between its animator and its timelines, with the time its parts get
void ActorBody::UpdateComponentsInOldOrder(float deltaTime)
{
	m_mesh->Update(deltaTime);
	m_collider->Update(deltaTime);
	m_skeleton->Update(deltaTime);
	m_animator->Update(deltaTime);
	if (m_actor != nullptr) m_actor->Tick(nullptr, false, ClockSteps{}, deltaTime);
	m_playlist->Update(deltaTime);
	GetComponent<HitMotion>()->Update(deltaTime);
	GetComponent<StageMover>()->Update(deltaTime);
	m_motor->Update(deltaTime);
}

void ActorBody::ReadVerdicts()
{
	EventBoard& board = m_actor->events;
	board.BeginTick();
	const std::wstring who = Debug::ToWideString(m_actor->id.c_str());
	const int hp = m_actor->stats.Find(kHpStat);
	if (const Event* damaged = board.Find(StatusResolver::kDamaged); damaged != nullptr && hp >= 0)
		Debug::Log(who + L" : HP " + std::to_wstring((int)m_actor->stats.Value(hp)) + L"/" + std::to_wstring((int)m_actor->stats.Max(hp)) +
			L" (-" + std::to_wstring((int)damaged->payload.value) + L")\n");
	if (board.Has(StatusResolver::kDied)) Debug::Log(who + L" : dead\n");
	m_verdictReactions.Run(board); // its actor file's "verdictReactions"
}

void ActorBody::UpdateCounterBoxes()
{
	if (m_actor == nullptr || m_actor->counterBoxWhen.empty()) return;
	// on only while its file's "counterBoxWhen" rows hold (while it attacks): that's the only time a counter can land
	SetCounterBoxes(m_colliders, m_def.colliders, !IsDead() && m_actor->behavior.AllTrue(m_actor->counterBoxWhen));
}

void ActorBody::StartReaction(HitReaction::Kind kind)
{
	BodyBlow blow = m_lastBlow;
	if (!m_hasBlow)
	{
		// no blow yet (F1's test button): as if hit straight from the front
		const float yawDegrees = transform->GetRotation().y;
		const float yaw = DirectX::XMConvertToRadians(yawDegrees);
		blow = { { -sinf(yaw), 0.0f, -cosf(yaw) }, yawDegrees };
	}
	m_bodyReactions.Start(blow, kind);
}

// after the animation blend (this tick's clip ran), before skinning
void ActorBody::ApplyBodyReactions(float deltaTime)
{
	BodyReactionFrame frame;
	frame.skeleton = m_skeleton;
	frame.deltaTime = deltaTime;
	// the Fury and counter holds also freeze the timeline but are not a hit stop: there a reaction keeps easing off
	frame.isHeld = m_holds.HitStopped(*m_playlist);
	frame.isReactionClipPlaying = StateParamOn("reactionClip");
	m_bodyReactions.Apply(frame);
}

bool ActorBody::StateParamOn(const char* paramId) const
{
	return m_actor != nullptr && m_actor->behavior.CurrentParamOn(paramId);
}

bool ActorBody::IsStateTimeline(const std::string& name) const
{
	return std::find(m_stateTimelines.begin(), m_stateTimelines.end(), name) != m_stateTimelines.end();
}

std::string ActorBody::AttackTag() const
{
	if (m_controller != nullptr && m_actor != nullptr) return m_actor->id + "." + m_pendingAttack;
	return m_attackTag;
}

void ActorBody::PlayStateTimeline(const std::string& name, bool restart) { m_playlist->Play(name, restart); }

void ActorBody::RunTowardTarget(float deltaTime, float speed)
{
	TurnTowardTarget(m_tracking.degreesPerFrame);
	TargetMoves::MoveForward(*this, speed * deltaTime);
}

void ActorBody::StartStrafe(float side, const std::string& timeline)
{
	m_strafeSign = side;
	m_playlist->Play(timeline);
}

void ActorBody::StrafeStep(float deltaTime, float speed)
{
	if (m_target != nullptr) TargetMoves::Orbit(*this, *m_target, m_strafeSign * speed * deltaTime);
	TurnTowardTarget(m_tracking.degreesPerFrame);
}

void ActorBody::StartPendingAttack()
{
	m_attackBoxes.NewAttack();
	m_attackSet.UseReloaded(m_pendingAttack); // a file saved since its last start plays from this start
	m_playlist->Play(m_pendingAttack);
}

void ActorBody::EndPendingAttack()
{
	PostToDirector("EnemyAttackEnded", m_pendingAttack); // a reaction to its wind-up lets go
}

void ActorBody::EnterPhaseBreak(const std::string& timeline)
{
	m_target = nullptr;
	ReleaseFuryHold();
	m_phases.EnterBreak(*m_playlist, timeline);
}

void ActorBody::HoldPhaseBreakPose(const std::string& timeline) { m_phases.HoldBreakPose(*m_playlist, timeline); }
bool ActorBody::IsTimelineFinished() const { return m_playlist->IsCurrentFinished(); }
void ActorBody::PlayCutsceneTimeline(const std::string& name, bool letGo) { m_phases.PlayCutsceneClip(*m_playlist, name, letGo); }
void ActorBody::EmitLandingDust() { EmitSlamRing(transform->GetPosition()); }

void ActorBody::StartNextPhase()
{
	m_phases.StartNext(*m_playlist);
	if (m_controller != nullptr) m_controller->RestartCooldown();
}

void ActorBody::ReleaseCounterHold()
{
	if (!m_holds.ReleaseCounterHold(*m_playlist)) return;
	if (!IsDead()) m_counterReleased = true; // -> its countered state (the hurt clip + bend) on the next update
}

void ActorBody::HoldForFury() { m_holds.HoldForFury(*m_playlist); }
void ActorBody::ReleaseFuryHold() { m_holds.ReleaseFuryHold(*m_playlist); }

void ActorBody::CycleRepeatAttack()
{
	if (m_controller != nullptr) m_controller->SetRepeatAttack(m_attackSet.CycleRepeat());
}

void ActorBody::EmitSlamRing(DirectX::XMFLOAT3 center)
{
	if (!m_groundSlam.IsOn()) return;
	m_groundSlam.Land(center, transform->GetPosition().y, SlamRadius(), m_particles, m_directorInbox, this);
}

float& ActorBody::SlamRadius()
{
	// asked only with a "groundSlam": Load refuses one whose box is missing, so the index is set once the body runs
	assert(m_slamIndex >= 0 && m_slamIndex < (int)m_def.colliders.size());
	return m_def.colliders[m_slamIndex].radius;
}

void ActorBody::PostToDirector(const char* id, const std::string& name)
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

void ActorBody::TurnTowardTarget(float maxDegrees, float yawOffset)
{
	if (m_target != nullptr) TargetMoves::TurnToward(*this, *m_target, maxDegrees, yawOffset);
}

float ActorBody::DistanceToTarget() const
{
	return m_target != nullptr ? TargetMoves::Distance(*this, *m_target) : FLT_MAX;
}

void ActorBody::DrawTuningUI()
{
	// its numbers are its actor file's, edited in the editor; here only test tools and read-outs
	if (m_controller != nullptr)
	{
		EnemyAIController::Tuning& aiTuning = m_controller->GetTuning();
		ImGui::SeparatorText("Attacks");
		const char* attackItems[] = { "cycle", "swipe", "pattern 1 (punch, hook, thrust)", "pattern 2 (punch, hook, swipe)", "pattern 3 (sequence + slam)" }; // after a roar; a run-in picks basic or pattern 1 at random
		int forced = aiTuning.forcedAttack + 1; // list index 0 = cycle
		if (ImGui::Combo("Next attack", &forced, attackItems, IM_ARRAYSIZE(attackItems))) aiTuning.forcedAttack = forced - 1;
	}
	if (m_slamHitbox != nullptr && ImGui::Button("Test slam ring"))
	{
		// under the slam box where it is now (its reach is the slam's tracking window in its attack file)
		EmitSlamRing(m_slamHitbox->GetCenterPosition());
	}
	for (size_t i = 0; i < m_def.colliders.size() && i < m_colliders.size(); ++i)
		if (m_def.colliders[i].role == ColliderRole::Counter)
		{
			ImGui::Text("Counter box: %s", m_colliders[i]->IsEnabled() ? "on" : "off");
			break;
		}
	if (m_actor != nullptr && m_actor->stats.Find("stagger") >= 0 && m_actor->stats.Find("staggerMax") >= 0)
	{
		ImGui::SeparatorText("Stagger");
		// read-only: the gauge is a stat, and only the Status resolver writes stats
		ImGui::Text("Points %.0f / %.0f", m_actor->stats.Value(m_actor->stats.Find("stagger")), m_actor->stats.Value(m_actor->stats.Find("staggerMax")));
	}
	if (m_hasReactions)
	{
		m_bodyReactions.DrawTuningUI();
		if (ImGui::Button("Test flinch")) StartReaction(HitReaction::Kind::Flinch);
	}
}

const char* ActorBody::HeadlessStateName() const
{
	// its behavior's current state's name ("Idle" before its behavior starts)
	const StateDef* state = m_actor != nullptr ? m_actor->behavior.Current() : nullptr;
	return state != nullptr ? state->name.c_str() : "Idle";
}

int ActorBody::HeadlessHp() const { return m_actor != nullptr ? (int)m_actor->stats.ValueOr(kHpStat, 0.0f) : 0; }
int ActorBody::HeadlessStagger() const { return m_actor != nullptr ? (int)m_actor->stats.ValueOr("stagger", 0.0f) : 0; }
float ActorBody::HeadlessFrame() const { return m_playlist->CurrentFrame(); }
