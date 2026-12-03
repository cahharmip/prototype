#include "DemoScene.h"
#include "../../Engine/Core/Renderer.h"
#include "../../Engine/Component/BaseCollider.h"
#include "../../Engine/Core/ResourceManager.h"
#include "../../Engine/Core/CollisionResolver.h"
#include "../../Engine/Core/SceneManager.h"
#include "../../Engine/Core/InputManager.h"
#include "../../Engine/Core/ImGuiLayer.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../../Engine/Core/GameTime.h"
#include "../../Engine/Core/Headless.h"
#include <cstdio>
#include "../../Engine/Core/GpuProfiler.h"
#include "FightCast.h"
#include "../Actor/Body/ActorBody.h"
#include "../Actor/Body/BodyMotor.h"
#include "../GameObject/HitMotion.h"
#include "../GameObject/StageMover.h"
#include "../GameObject/IHitReceiver.h"
#include "EventResolver.h"
#include "TesterModes.h"
#include <functional>
#include <random>
#include <algorithm>
#include <cmath>

// headless (Engine/Core/Headless.h): one JSON line per tick, fixed field order, floats %.4f
static std::string s_headlessHits;   // this tick's HitResult types, filled after the resolver ran
static std::string s_headlessWhyNot; // --trace: this tick's why-not objects from every actor's behavior
// the player actor: its body + the actor that owns it; no body = null
static std::string HeadlessPlayerJson(GameObject* body, const std::vector<std::unique_ptr<ActorRuntime>>& actors)
{
	if (body == nullptr) return "null";
	const ActorRuntime* a = nullptr;
	for (const auto& x : actors) if (x->body == body) a = x.get();
	const DirectX::XMFLOAT3 pp = body->transform->GetPosition();
	const TimelinePlaylist* tl = body->GetComponent<TimelinePlaylist>();
	const char* state = a != nullptr && a->behavior.Current() != nullptr ? a->behavior.Current()->name.c_str() : "-";
	const int hp = a != nullptr ? (int)a->stats.ValueOr("hp", 0.0f) : 0;
	const int slot = a != nullptr ? a->input.SlotAction() : -1;
	const char* action = slot >= 0 ? a->input.Defs()[slot].id.c_str() : "none";
	// effects only while one is on: a log with no effect is byte-identical to the logs from before this field
	std::string effects;
	if (a != nullptr)
		for (const EffectSet::Active& e : a->effects.ActiveEffects())
			if (e.stacks > 0) effects += std::string(effects.empty() ? "" : ",") + "\"" + (*a->effects.Defs())[e.def].id + "\":" + std::to_string(e.stacks);
	// rage (S12) only while the meter is not empty, for the same reason: a fight with no hit logs as before
	std::string rage;
	if (const float r = a != nullptr ? a->stats.ValueOr("rage", 0.0f) : 0.0f; r > 0.0f)
	{
		char rs[32];
		snprintf(rs, sizeof(rs), ",\"rage\":%.4f", r);
		rage = rs;
	}
	char s[512];
	snprintf(s, sizeof(s), "{\"state\":\"%s\",\"pos\":[%.4f,%.4f,%.4f],\"yaw\":%.4f,\"hp\":%d,\"frame\":%.4f,\"buffer\":{\"action\":\"%s\",\"frames\":%d}",
		state, pp.x, pp.y, pp.z, body->transform->GetRotation().y, hp, tl != nullptr ? tl->CurrentFrame() : 0.0f, action, a != nullptr ? a->input.SlotFramesLeft() : 0);
	return s + rage + (effects.empty() ? std::string() : ",\"effects\":{" + effects + "}") + "}";
}
static void HeadlessLogTick(const std::string& player, Enemy* e)
{
	char enemy[512] = "null"; // no enemy (its actor file was refused or is missing)
	if (e != nullptr)
	{
		const DirectX::XMFLOAT3 ep = e->transform->GetPosition();
		snprintf(enemy, sizeof(enemy), "{\"state\":\"%s\",\"pos\":[%.4f,%.4f,%.4f],\"yaw\":%.4f,\"hp\":%d,\"stagger\":%d,\"frame\":%.4f}",
			e->HeadlessStateName(), ep.x, ep.y, ep.z, e->transform->GetRotation().y, e->HeadlessHp(), e->HeadlessStagger(), e->HeadlessFrame());
	}
	char line[1024];
	snprintf(line, sizeof(line), "{\"tick\":%d,\"input\":[%s],\"player\":%s,\"enemy\":%s,\"timescale\":%.4f,\"hits\":[%s]",
		Headless::Tick(), Headless::PressedText().c_str(), player.c_str(), enemy, GameTime::GetTimeScale(), s_headlessHits.c_str());
	// the trace can be long: it goes after the fixed-size part
	const std::string whyNot = s_headlessWhyNot.empty() ? std::string() : ",\"whynot\":[" + s_headlessWhyNot + "]";
	Headless::WriteLine(line + whyNot + "}");
}

void DemoScene::Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height)
{
	m_width = width;
	m_height = height;
	m_device = device;
	m_context = context;
	m_renderer = renderer;
	//DebugRenderer
	m_HitboxDebugRenderer.Init(device, L"Engine/Shader/");
	//Particle System
	m_particles.Init(device, L"Engine/Shader/");
	m_vfx.Init(device, &m_particles, "Game/Assets/Vfx/"); // the atlas + every effect file (hot reload)
	// Main camera
	m_main_camera = std::make_unique<MainCamera>();
	m_main_camera->Init(device);
	m_main_camera->LoadTuning(kCameraPath); // before the Director loads: its camera.Kick cues are checked against it
	m_camera = m_main_camera->GetComponent<CameraComponent>();

	m_skybox = std::make_unique<Skybox>();
	std::string skyFaces[6] = {
		"Game/Assets/Texture/sky_17_2k/sky_17_cubemap_2k/px.png",
		"Game/Assets/Texture/sky_17_2k/sky_17_cubemap_2k/nx.png",
		"Game/Assets/Texture/sky_17_2k/sky_17_cubemap_2k/py.png",
		"Game/Assets/Texture/sky_17_2k/sky_17_cubemap_2k/ny.png",
		"Game/Assets/Texture/sky_17_2k/sky_17_cubemap_2k/pz.png",
		"Game/Assets/Texture/sky_17_2k/sky_17_cubemap_2k/nz.png",
	};
	if (!m_skybox->Init(device, skyFaces))
	{
		MessageBox(nullptr, L"Skybox: failed to load cubemap faces", L"Error", MB_OK);
	}

	m_arena = std::make_unique<Arena>();
	m_arena->Init(device);
	m_arenaPtr = m_arena.get();
	m_objects.push_back(std::move(m_arena));

	//std::random_device rd;
	//std::mt19937 gen(rd());
	//int testloadbalance_player_amount = 1; //200 is the limit that make frame rate drop noticable.
	//std::uniform_int_distribution<int> distr(0, testloadbalance_player_amount);

	// The actors come from the actor files; each gets a body from its file's "body" section (S2b). The behaviors start
	// only after that, so a Task's Enter plays on a body that is there.
	m_playerBody = nullptr;
	m_playerScript = nullptr;
	m_status.Load(FightCast::kStatusPath);
	// every actor file, checked and built the one way the title's list of refused files is made too
	FightCast cast;
	cast.Build(device, m_status.VerdictEventIds());
	ActorBody* playerBody = nullptr;
	for (FightCast::Member& member : cast.members)
	{
		ActorBody* body = member.body.get();
		body->transform->SetPosition(m_playerSpot.x, m_playerSpot.y, m_playerSpot.z);
		const float scale = body->DefaultScale();
		body->transform->SetScale(scale, scale, scale);
		body->Motor()->SetCamera(m_camera);
		body->SetVfx(&m_vfx);
		member.actor->behavior.Start();
		if (member.actor->id == kPlayerActorId)
		{
			playerBody = body;
			m_playerStageBody = StageBodyOf(*member.actor);
			body->GetComponent<StageMover>()->SetStage(&m_arenaPtr->GetCollision(), &m_tune.stage, &m_playerStageBody);
		}
		m_actors.push_back(std::move(member.actor));
		m_objects.push_back(std::move(member.body)); // before the enemy: the legacy update and hit-check order
	}
	m_playerBody = playerBody;
	m_status.CheckActors(m_actors); // the rage names in status.json against the actors that made it (Q-13)
	if (playerBody != nullptr)
	{
		BodyMotor* motor = playerBody->Motor();
		m_playerScript = [motor](bool scripted, DirectX::XMFLOAT3 move) { motor->SetScripted(scripted, move); };
	}

	// no enemy (its file refused or missing): the fight runs without one, nothing reads it
	Enemy* enemyPtr = nullptr;
	if (cast.enemyActor == nullptr) Debug::Log(L"DemoScene: no \"" + Debug::ToWideString(FightCast::kEnemyActorId) + L"\" actor in " + Debug::ToWideString(FightCast::kActorsFolder) + L": the fight has no enemy\n");
	else if (cast.enemy != nullptr) // null: its load check refused it (logged)
	{
		m_enemy = std::move(cast.enemy);
		m_enemy->Init(device);
		m_enemy->SetVfx(&m_vfx);
		const float scale = m_enemy->DefaultScale();
		m_enemy->transform->SetScale(scale, scale, scale);
		m_enemy->transform->SetPosition(5.0f, 0.0f, 5.0f);
		m_enemyStageBody = StageBodyOf(*cast.enemyActor);
		m_enemy->GetComponent<StageMover>()->SetStage(&m_arenaPtr->GetCollision(), &m_tune.stage, &m_enemyStageBody);
		enemyPtr = m_enemy.get();
		m_objects.push_back(std::move(m_enemy));
	}

	m_main_camera->SetTargets(m_playerBody, enemyPtr);
	m_main_camera->SetCollisionWorld(&m_arenaPtr->GetCollision()); // R11 spring arm
	m_main_camera->SetEnemyBody(m_enemyStageBody.radius, m_enemyStageBody.height);
	if (playerBody != nullptr)
	{
		BodyMotor* motor = playerBody->Motor();
		motor->SetLockTarget(enemyPtr);
		m_main_camera->SetLockSource([motor] { return motor->IsLockedOn(); });
	}
	if (enemyPtr != nullptr)
	{
		if (!m_lookDev) enemyPtr->SetTarget(m_playerBody); // no player / look-dev: no target -> the enemy stays in Idle
		enemyPtr->SetParticles(&m_particles);
		enemyPtr->SetDirectorInbox(&m_director.Inbox());
	}
	m_vfx.StopAll(); // a restarted run starts with no delayed / looped spawns from the last one

	m_director.SetCamera(m_main_camera.get());
	m_director.SetParticles(&m_particles);
	m_director.SetVfx(&m_vfx, &m_tune.hitVfx);
	m_screenFx.SetTuning(&m_tune.screen);
	m_screenFx.Reset();
	m_director.SetScreenFx(&m_screenFx);
	m_aura.SetVfx(&m_vfx);
	m_aura.Load(kAuraPath); // after the VFX library: it checks its effect names
	m_rageGauge.Load(kRageGaugePath);
	m_director.SetAura(&m_aura);
	// no enemy: none of its attacks posts, so the Director skips its rows naming them (as for one refused attack file)
	m_director.SetEventNames(enemyPtr != nullptr ? enemyPtr->DirectorEventNames() : EnemyAttackEvents::Names{});
	m_director.SetRefusedSources(enemyPtr != nullptr ? enemyPtr->RefusedAttacks() : ActorTimelines::NamesOf(FightCast::kEnemyActorId));
	m_director.Load(kDirectorPath);
	m_director.Reset();
	for (auto& actor : m_actors) actor->directorInbox = &m_director.Inbox();
	// the headless flag, or the mode a tester kept through a Retry; then every game flag has been read
	Headless::RefuseFlagProblems(TesterModes::Apply(m_actors));
	if (Headless::TraceOn())
		for (auto& actor : m_actors) { actor->behavior.SetTrace(true); actor->behavior.SetTraceSink(&s_headlessWhyNot); }

	m_enemyPtr = enemyPtr;
	m_status.SetEventBus(&m_eventBus);
	m_hudGauges.Load(kHudPath);
	m_hudGauges.Build(m_eventBus, [this](const std::string& actorId) { return FindActorBody(actorId); });
	m_flow = Flow::Playing;
	m_flowTime = 0.0f;
	m_pendingScene.clear();
	m_enemyWasRoaring = false;
	if (!Headless::Active() && m_playIntro && !m_lookDev && m_playerBody != nullptr && enemyPtr != nullptr) StartIntro(); // the intro is the player's run-in
	else if (m_playerBody == nullptr && enemyPtr != nullptr)
	{
		// no player to follow: the camera stands where the player would and watches the enemy
		m_main_camera->BeginCinematic();
		m_main_camera->SetCinematicShot({ m_playerSpot.x, m_playerSpot.y + m_playerStageBody.height, m_playerSpot.z }, enemyPtr, m_enemyStageBody.height * 0.5f, 0.0f);
	}
	m_lookTick = 0;
	if (m_lookDev && !ImGuiLayer::Get().IsDebugVisible()) ImGuiLayer::Get().ToggleDebug(); // the panel is the point

	// R09: the look is data, shared with the look-dev scene through the renderer
	m_look = &m_renderer->Look(kLookName);

}

void DemoScene::Update(uint64_t deltaTime)
{
	float dT_f = deltaTime / 1000000.0f;
	s_headlessHits.clear();
	s_headlessWhyNot.clear();
	if (Headless::Active())
	{
		std::string forced = Headless::TakeEnemyAttack(); // before the enemy updates: it acts on it this tick
		if (!forced.empty() && m_enemyPtr != nullptr) m_enemyPtr->ForceNextAttack(forced);
	}
	if (m_lookDev) UpdateLookDev(); // before gameDt: the slow-mo hold sets the time scale for this tick
	float gameDt = dT_f * GameTime::GetTimeScale();
	UpdateActors(dT_f);
	UpdateObjectsOnChannels(dT_f); 
	ResolveWalls(); 
	bool roaring = m_enemyPtr != nullptr && m_enemyPtr->IsRoaring();
	if (roaring && !m_enemyWasRoaring && m_flow == Flow::Playing)
		m_main_camera->Shake(2.0f, m_fightRoarShakeAmplitude, 0.6f, m_roarShakeRampIn); // the roar is cut to 2 s
	m_enemyWasRoaring = roaring;
	m_main_camera->SetEnemyBody(m_enemyStageBody.radius, m_enemyStageBody.height);
	m_main_camera->SetAspect(m_height > 0 ? (float)m_width / (float)m_height : 1.0f); // every frame: the window can be resized
	m_main_camera->Update(dT_f); // must run after UpdateObjects so it orbits the player's position for THIS frame, not last frame's
	// R11b: a body the camera is nearly inside is dithered away, not drawn over the whole screen
	if (MeshRenderer* mesh = m_playerBody != nullptr ? m_playerBody->GetComponent<MeshRenderer>() : nullptr)
		mesh->SetFade(m_main_camera->OcclusionFade(m_playerBody->transform->GetPosition(), m_playerStageBody.radius, m_playerStageBody.height));
	if (m_enemyPtr != nullptr && m_enemyPtr->GetLookMesh()) m_enemyPtr->GetLookMesh()->SetFade(m_main_camera->OcclusionFade(m_enemyPtr->transform->GetPosition(), m_enemyStageBody.radius, m_enemyStageBody.height));

	// D-02: Event resolver (collisions -> HitResult) -> Status resolver (the verdict, the only HP writer) ->
	// Director (cues, with the verdict as context, then its inbox)
	const std::vector<HitResult> hits = EventResolver::Resolve(GetComponents<Collider>());
	{
		std::vector<GameObject*> bodies;
		for (const auto& actor : m_actors) if (actor->body != nullptr) bodies.push_back(actor->body);
		m_status.DrainMeters(bodies); // before the hits: a mode that ran out this tick empties the meter first
	}
	const std::vector<StatusResult> verdict = m_status.Resolve(hits);
	for (const StatusResult& v : verdict)
		if (v.victim != nullptr && v.victim == m_playerBody)
			Debug::Log(L"Status: player took " + std::to_wstring(v.damage) + L", hp " + std::to_wstring((int)v.hpBefore) + L" -> " + std::to_wstring((int)v.hpAfter) +
				(v.died ? L", died" : L"") + L"\n");
	m_director.Resolve(hits, verdict);
	for (const HitResult& r : hits) // headless: this tick's hit types for the tick line
	{
		static const char* kHit[] = { "None", "Normal", "Absorbed", "Counter", "PerfectDodge" };
		if (r.type == HitType::None) continue;
		const char* victim = r.victim == m_playerBody && m_playerBody != nullptr ? "Player" : r.victim == m_enemyPtr ? "Enemy" : "Other";
		s_headlessHits += std::string(s_headlessHits.empty() ? "\"" : ",\"") + kHit[(int)r.type] + ":" + victim + "\"";
	}
	m_director.Update(dT_f);
	// the bodies the Director told to move (pushback / knockback) move now, the moment the old resolver moved them
	for (std::unique_ptr<GameObject>& obj : m_objects)
		if (HitMotion* motion = obj->GetComponent<HitMotion>()) motion->Advance(dT_f, dT_f * GameTime::ScaleOf(obj.get()));
	m_particles.emissive = m_tune.hitVfx.sparkEmissive;
	UpdateEmbers(gameDt); // R08
	m_aura.Update(); // the auras' loops to where their bodies are now, before they spawn
	m_vfx.Update(gameDt); // delayed / looped emitters + its file watch, before the particles move
	m_particles.Update(gameDt, dT_f); // each on its look's clock (flashes on real time, dust on the world's)
	m_screenFx.Update(dT_f); // after the Director: this tick's tells (hurt, slow-mo) are in
	m_rageGauge.Update(dT_f);

	if (InputManager::Get().IsKeyPressed(VK_F1)) ImGuiLayer::Get().ToggleDebug();
	// the enemy repeats one attack (enemy_attack_test.json names the key), so a saved timeline change can be watched again and again
	if (const int key = m_enemyPtr != nullptr ? m_enemyPtr->RepeatAttackKey() : -1; key >= 0 && InputManager::Get().IsKeyPressed(key)) m_enemyPtr->CycleRepeatAttack();
	UpdateFlow(dT_f);

	if (Headless::Active()) HeadlessLogTick(HeadlessPlayerJson(m_playerBody, m_actors), m_enemyPtr);
	if (!m_pendingScene.empty())
	{
		SceneManager::GetInstance().SetScene(m_pendingScene);
		return;
	}
}

void DemoScene::UpdateFlow(float deltaTime) //TODO: Change it into coroutine/sequencer later
{
	m_flowTime += deltaTime;

	switch (m_flow)
	{
	case Flow::Intro:
		if (SkipPressed() && m_introStep != IntroStep::Release)
		{
			WarpToSpots();
			FinishIntro(kSkipReleaseSeconds);
		}
		else UpdateIntro(deltaTime);
		break;
	case Flow::PhaseChange:
		if (SkipPressed() && m_phaseStep != PhaseStep::Release) FinishPhaseChange(kSkipReleaseSeconds);
		else UpdatePhaseChange(deltaTime);
		break;
	case Flow::Playing:
		if (PlayerDead())
		{
			ChangeFlow(Flow::PlayerDown);
			if (m_enemyPtr != nullptr) m_enemyPtr->SetTarget(nullptr);
		}
		else if (m_enemyPtr != nullptr && m_enemyPtr->AtPhaseLine())
		{
			StartPhaseChange();
		}
		else if (m_enemyPtr != nullptr && m_enemyPtr->IsDead())
		{
			ChangeFlow(Flow::Victory);
			m_main_camera->FocusOn(m_enemyPtr);
		}
		break;
	case Flow::PlayerDown:
		if (m_flowTime >= m_playerDownSeconds)
		{
			ChangeFlow(Flow::Continue);
			m_continueCount = m_continueSeconds;
		}
		break;
	case Flow::Continue:
		m_continueCount -= deltaTime;
		if (InputManager::Get().IsKeyPressed('R') || InputManager::Get().GetPad().IsPressed(PadButton::Options)) // pad: OPTIONS (start), as on the title
		{
			m_pendingScene = "DemoScene";
		}
		else if (m_continueCount <= 0.0f)
		{
			m_pendingScene = "TitleScene";
		}
		break;
	case Flow::Victory:
		if (m_flowTime >= m_victoryHoldSeconds) ChangeFlow(Flow::FadeToTitle);
		break;
	case Flow::FadeToTitle:
		if (m_flowTime >= m_fadeSeconds) m_pendingScene = "TitleScene";
		break;
	default:
		break;
	}
}

// ------------------------------------------------------------------------------------------------
// Intro. The scene drives it with what's already there: the player in scripted mode (his own states run,
// so he runs, turns and stops as with the keys), the enemy without a target (stays in Idle), and the camera's
// cinematic state + shake + FOV layers. Real seconds (the intro isn't slowed by the game's time scale).
// ------------------------------------------------------------------------------------------------
void DemoScene::StartIntro()
{
	ChangeFlow(Flow::Intro);
	SetIntroStep(IntroStep::PlayerEnter);

	// player: behind his spot, on the far side from the enemy, facing it
	float dx = m_enemySpot.x - m_playerSpot.x, dz = m_enemySpot.z - m_playerSpot.z;
	float len = sqrtf(dx * dx + dz * dz);
	float nx = len > 0.001f ? dx / len : 0.0f, nz = len > 0.001f ? dz / len : 1.0f;
	m_playerBody->transform->SetPosition(m_playerSpot.x - nx * m_playerEnterDistance, 0.0f, m_playerSpot.z - nz * m_playerEnterDistance);
	m_playerBody->transform->SetRotation(0.0f, DirectX::XMConvertToDegrees(atan2f(nx, nz)), 0.0f);
	if (m_playerScript) m_playerScript(true, { nx, 0.0f, nz });

	// enemy: high above its spot, no target, held pose, hidden until it drops (far out of view up there)
	m_enemyPtr->SetTarget(nullptr);
	m_enemyPtr->transform->SetPosition(m_enemySpot.x, m_dropHeight, m_enemySpot.z);
	m_enemyPtr->transform->SetRotation(0.0f, DirectX::XMConvertToDegrees(atan2f(-nx, -nz)), 0.0f); // facing the player
	m_enemyPtr->PlayIntroHold();
	m_enemyFallSpeed = 0.0f;

	// camera: low, in front of the player's spot and off to the side, watching him run in
	m_main_camera->BeginCinematic();
	float sx = -nz, sz = nx; // the side, perpendicular to the player -> enemy line
	m_main_camera->SetCinematicShot({ m_playerSpot.x + nx * 2.5f + sx * 2.0f, 0.8f, m_playerSpot.z + nz * 2.5f + sz * 2.0f },
		m_playerBody, 1.1f, 0.0f);
}

void DemoScene::UpdateIntro(float deltaTime)
{
	m_introTime += deltaTime;
	DirectX::XMFLOAT3 p = m_playerBody->transform->GetPosition();
	float dx = m_enemySpot.x - m_playerSpot.x, dz = m_enemySpot.z - m_playerSpot.z;
	float len = sqrtf(dx * dx + dz * dz);
	float nx = len > 0.001f ? dx / len : 0.0f, nz = len > 0.001f ? dz / len : 1.0f;

	switch (m_introStep)
	{
	case IntroStep::PlayerEnter:
	{
		// stop when he reaches (or passes) his spot
		float along = (p.x - m_playerSpot.x) * nx + (p.z - m_playerSpot.z) * nz;
		if (along >= 0.0f || m_introTime > 4.0f)
		{
			if (m_playerScript) m_playerScript(true, { 0.0f, 0.0f, 0.0f });
			SetIntroStep(IntroStep::PlayerSettle);
		}
		break;
	}
	case IntroStep::PlayerSettle:
		if (m_introTime >= m_settleSeconds)
		{
			// camera: behind the player, low, looking up at where the enemy will land
			m_main_camera->SetCinematicShot({ p.x - nx * 3.0f - nz * 1.0f, 0.6f, p.z - nz * 3.0f + nx * 1.0f }, m_enemyPtr, 2.0f, 0.5f);
			SetIntroStep(IntroStep::EnemyFall);
		}
		break;
	case IntroStep::EnemyFall:
	{
		m_enemyFallSpeed += m_dropGravity * deltaTime;
		DirectX::XMFLOAT3 e = m_enemyPtr->transform->GetPosition();
		e.y -= m_enemyFallSpeed * deltaTime;
		if (e.y <= 0.0f)
		{
			e.y = 0.0f;
			m_main_camera->Shake(m_landShakeSeconds, m_landShakeAmplitude);
			m_enemyPtr->EmitLandingDust();
			SetIntroStep(IntroStep::Landed);
		}
		m_enemyPtr->transform->SetPosition(e);
		break;
	}
	case IntroStep::Landed:
		if (m_introTime >= m_landHoldSeconds)
		{
			// push in on it (FOV) and shake for as long as it roars
			m_enemyPtr->PlayIntroRoar();
			m_main_camera->BlendFov(m_roarFov, m_roarFovSeconds);
			m_main_camera->Shake(2.0f, m_roarShakeAmplitude, 0.75f, m_roarShakeRampIn);
			SetIntroStep(IntroStep::Roar);
		}
		break;
	case IntroStep::Roar:
		if (m_enemyPtr->IsTimelineFinished()) FinishIntro(m_releaseSeconds);
		break;
	case IntroStep::Release:
		if (m_introTime >= m_releaseSeconds) ChangeFlow(Flow::Playing);
		break;
	}
}

// back to the normal camera, behind the player facing the enemy; the fight starts
void DemoScene::FinishIntro(float releaseSeconds)
{
	DirectX::XMFLOAT3 p = m_playerBody->transform->GetPosition();
	DirectX::XMFLOAT3 e = m_enemyPtr->transform->GetPosition();
	m_main_camera->BlendFov(m_main_camera->BaseFov(), releaseSeconds);
	m_main_camera->EndCinematic(releaseSeconds, DirectX::XMConvertToDegrees(atan2f(e.x - p.x, e.z - p.z)));
	if (m_playerScript) m_playerScript(false, { 0.0f, 0.0f, 0.0f });
	m_enemyPtr->SetTarget(m_playerBody);
	SetIntroStep(IntroStep::Release);
}

bool DemoScene::SkipPressed()
{
	return InputManager::Get().IsKeyPressed(VK_RETURN) || InputManager::Get().GetPad().IsPressed(PadButton::Options);
}

void DemoScene::WarpToSpots()
{
	float dx = m_enemySpot.x - m_playerSpot.x, dz = m_enemySpot.z - m_playerSpot.z;
	float len = sqrtf(dx * dx + dz * dz);
	float nx = len > 0.001f ? dx / len : 0.0f, nz = len > 0.001f ? dz / len : 1.0f;
	m_playerBody->transform->SetPosition(m_playerSpot.x, 0.0f, m_playerSpot.z);
	m_playerBody->transform->SetRotation(0.0f, DirectX::XMConvertToDegrees(atan2f(nx, nz)), 0.0f);
	m_enemyPtr->transform->SetPosition(m_enemySpot.x, 0.0f, m_enemySpot.z);
	m_enemyPtr->transform->SetRotation(0.0f, DirectX::XMConvertToDegrees(atan2f(-nx, -nz)), 0.0f);
}

// ------------------------------------------------------------------------------------------------
// Phase change (the phase 2 mockup). The enemy's own PhaseBreak state holds its hurt pose and ignores hits; the
// scene drives the rest with the intro's pieces: cinematic shots, FOV, shake, the roar, plus the rage aura.
// ------------------------------------------------------------------------------------------------
void DemoScene::StartPhaseChange()
{
	ChangeFlow(Flow::PhaseChange);
	SetPhaseStep(PhaseStep::Finisher);
	if (m_playerScript) m_playerScript(true, { 0.0f, 0.0f, 0.0f }); // his input is off until the release
}

void DemoScene::EnterPhaseBreak()
{
	WarpToSpots(); // hidden by the cut
	float dx = m_enemySpot.x - m_playerSpot.x, dz = m_enemySpot.z - m_playerSpot.z;
	float len = sqrtf(dx * dx + dz * dz);
	float nx = len > 0.001f ? dx / len : 0.0f, nz = len > 0.001f ? dz / len : 1.0f;
	// behind the player, low, looking at the boss (the intro's landing shot), as a cut
	m_main_camera->BeginCinematic();
	m_main_camera->SetCinematicShot({ m_playerSpot.x - nx * 3.0f - nz * 1.0f, 0.6f, m_playerSpot.z - nz * 3.0f + nx * 1.0f }, m_enemyPtr, 2.0f, 0.0f);
	SetPhaseStep(PhaseStep::Break);
}

void DemoScene::UpdatePhaseChange(float deltaTime)
{
	m_phaseTime += deltaTime;
	switch (m_phaseStep)
	{
	case PhaseStep::Finisher:
		if (m_phaseTime >= kPhaseFinisherSeconds) EnterPhaseBreak();
		break;
	case PhaseStep::Break:
		if (m_phaseTime >= kPhaseBreakSeconds)
		{
			// it rises in a red burst; the rage aura stays on through the next phase
			m_aura.Show("rage", m_enemyPtr, 3);
			m_vfx.Play("rage_burst", VfxLibrary::AtFeet(*m_enemyPtr, 1.0f, 2.0f));
			m_enemyPtr->EmitLandingDust();
			float dx = m_enemySpot.x - m_playerSpot.x, dz = m_enemySpot.z - m_playerSpot.z;
			float len = sqrtf(dx * dx + dz * dz);
			float nx = len > 0.001f ? dx / len : 0.0f, nz = len > 0.001f ? dz / len : 1.0f;
			// low, in front of it on the player's side, a little off to the side
			m_main_camera->SetCinematicShot({ m_enemySpot.x - nx * 4.5f + nz * 1.8f, 0.4f, m_enemySpot.z - nz * 4.5f - nx * 1.8f }, m_enemyPtr, 2.2f, 0.35f);
			SetPhaseStep(PhaseStep::Burst);
		}
		break;
	case PhaseStep::Burst:
		if (m_phaseTime >= kPhaseBurstSeconds)
		{
			m_enemyPtr->PlayPhaseRoar();
			m_main_camera->BlendFov(m_roarFov, m_roarFovSeconds);
			m_main_camera->Shake(2.0f, m_roarShakeAmplitude, 0.75f, m_roarShakeRampIn);
			SetPhaseStep(PhaseStep::Roar);
		}
		break;
	case PhaseStep::Roar:
		if (m_enemyPtr->IsTimelineFinished()) FinishPhaseChange(m_releaseSeconds);
		break;
	case PhaseStep::Release:
		if (m_phaseTime >= m_releaseSeconds) ChangeFlow(Flow::Playing);
		break;
	}
}

void DemoScene::FinishPhaseChange(float releaseSeconds)
{
	if (m_phaseStep == PhaseStep::Finisher) EnterPhaseBreak(); // a skip before the cut still warps
	m_aura.Show("rage", m_enemyPtr, 3);
	m_status.RefillHp(m_enemyPtr);
	m_enemyPtr->StartNextPhase();
	m_enemyPtr->SetTarget(m_playerBody);
	DirectX::XMFLOAT3 p = m_playerBody->transform->GetPosition();
	DirectX::XMFLOAT3 e = m_enemyPtr->transform->GetPosition();
	m_main_camera->BlendFov(m_main_camera->BaseFov(), releaseSeconds);
	m_main_camera->EndCinematic(releaseSeconds, DirectX::XMConvertToDegrees(atan2f(e.x - p.x, e.z - p.z)));
	if (m_playerScript) m_playerScript(false, { 0.0f, 0.0f, 0.0f });
	SetPhaseStep(PhaseStep::Release);
}

void DemoScene::Draw(uint64_t deltaTime)
{
	// R09: the scene only describes the view; the Renderer runs the shadow pass, the frame constants, the sky and
	// tells the post-process about the camera (in that fixed order, no "call before X" rules for the scene)
	float drain = std::clamp(GetPlayerDownProgress() / m_drainEnd, 0.0f, 1.0f);
	if (m_lookDev && m_lookDrain > 0.0f) drain = m_lookDrain;

	FrameView view;
	view.view = m_camera->GetShaderViewMatrix();
	view.projection = m_camera->GetProjectionMatrix(m_width, m_height);
	view.cameraPos = m_main_camera->transform->GetPosition();
	view.nearZ = m_camera->GetNearZ();
	view.farZ = m_camera->GetFarZ();
	view.look = m_look;
	view.saturation = (std::min)(1.0f - drain, m_screenFx.Saturation()); // whichever takes more colour away
	view.sky = m_skybox.get();
	view.echo = m_screenFx.Echo();
	if (DirectX::XMFLOAT3 center{}; FightCenter(center))
	{
		view.hasFocus = true; // between the fighters
		view.shadowCenter = center;
		view.focusPoint = { view.shadowCenter.x, view.shadowCenter.y + m_look->focusHeight, view.shadowCenter.z };
	}
	std::vector<GameObject*> casters;
	casters.reserve(m_objects.size());
	for (std::unique_ptr<GameObject>& obj : m_objects) casters.push_back(obj.get());

	m_renderer->BeginView(view, casters);
	for (std::unique_ptr<GameObject>& obj : m_objects)
	{
		GameObject* o = obj.get();
		m_renderer->DrawObject(o);

		bool isPlayer = o == m_playerBody;
		bool isEnemy = o == m_enemyPtr;
		bool drawBoxes = m_showHitboxes && ((isPlayer && m_showPlayerBoxes) || (isEnemy && m_showEnemyBoxes) || (!isPlayer && !isEnemy));
		if (drawBoxes)
		{
			if (BaseCollider* col = obj->GetComponent<BaseCollider>()) col->DrawDebug(m_HitboxDebugRenderer);
			if (Collider* col = obj->GetComponent<Collider>())
				for (auto& subcol : col->GetAllCollider()) subcol->DrawDebug(m_HitboxDebugRenderer);
		}
	}
	{
		// VFX soft particles read this frame's depth (handed in by Main, never kept: a resize re-creates it)
		ParticleDepthInputs depth{ m_renderer->SceneDepthReadOnly(), m_renderer->SceneDepthSrv(), view.nearZ, view.farZ };
		m_particles.Draw(m_context, view.cameraPos, depth);
		GpuProfiler::Get().Mark(m_context, "Particles");
	}
	m_HitboxDebugRenderer.Flush(m_context);
	m_renderer->EndView();

	DrawHud();
	DrawDebugUI();
}

void DemoScene::UpdateLookDev()
{
	++m_lookTick;
	// slow-mo hold: what a counter's slow motion looks like, for as long as you want to study it
	if (m_lookSlowHold) GameTime::SetTimeScale(m_lookSlowScale);
	else if (m_lookSlowWasHolding) GameTime::SetTimeScale(1.0f);
	// debug tool: the receiver's own verbs, the ones the Director's screenFx.Play / Stop call (an open window here)
	if (m_lookSlowHold && !m_lookSlowWasHolding) m_screenFx.Play(kSlowMoProfile, SlowWindow{});
	else if (!m_lookSlowHold && m_lookSlowWasHolding) m_screenFx.Stop(kSlowMoProfile);
	m_lookSlowWasHolding = m_lookSlowHold;
	if (m_lookRepeat && m_lookRepeatTicks > 0 && m_lookTick % m_lookRepeatTicks == 0) FireLookHit(m_lookRepeatType);
	UpdateLookOrbit();
}

void DemoScene::UpdateLookOrbit()
{
	GameObject* target = m_lookOrbitTarget == 0 ? m_playerBody : (GameObject*)m_enemyPtr;
	if (m_lookOrbit && target != nullptr)
	{
		DirectX::XMFLOAT3 t = target->transform->GetPosition();
		const float yaw = DirectX::XMConvertToRadians(m_lookOrbitYaw), pitch = DirectX::XMConvertToRadians(m_lookOrbitPitch);
		DirectX::XMFLOAT3 eye{ t.x + sinf(yaw) * cosf(pitch) * m_lookOrbitDistance, t.y + m_lookOrbitHeight + sinf(pitch) * m_lookOrbitDistance,
			t.z + cosf(yaw) * cosf(pitch) * m_lookOrbitDistance };
		if (!m_lookOrbitWas) m_main_camera->BeginCinematic();
		m_main_camera->SetCinematicShot(eye, target, m_lookOrbitHeight, 0.0f); // 0 = no blend: follows the sliders
	}
	else if (m_lookOrbitWas) m_main_camera->EndCinematic(0.3f, 0.0f);
	m_lookOrbitWas = m_lookOrbit && target != nullptr;
}

void DemoScene::FireLookHit(int type)
{
	if (m_playerBody == nullptr || m_enemyPtr == nullptr) return;
	// through the real Director: hit stop, push back, sparks, camera, slow motion, exactly as in the fight
	HitResult r{};
	switch (type)
	{
	case 0: r = { m_enemyPtr, m_playerBody, HitType::Normal }; break;
	case 1: r = { m_playerBody, m_enemyPtr, HitType::Normal }; break;
	case 2: r = { m_playerBody, m_enemyPtr, HitType::Counter }; break;
	case 3: r = { m_enemyPtr, m_playerBody, HitType::PerfectDodge }; break;
	default: r = { m_playerBody, m_enemyPtr, HitType::Absorbed }; break;
	}
	m_director.Resolve({ r }, {}); // presentation only: no verdict, so the look-dev fighters never lose HP
	// no verdict here, so the player_hurt cue (verdict hpLost) can't match: the debug tool calls the receiver's verb itself
	if (type == 0) m_screenFx.PlayHurtFlash();
}

void DemoScene::DrawLookDevUI()
{
	// its own window on the right: the F1 tuning panel stays on the left, the frame in the middle
	const ImGuiViewport* vp = ImGui::GetMainViewport();
	// below the boss HP bar (the HUD draws on top of every window)
	ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - 10.0f, vp->WorkPos.y + 70.0f), ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
	ImGui::SetNextWindowBgAlpha(0.85f);
	if (!ImGui::Begin("Look-dev", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) { ImGui::End(); return; }
	if (ImGui::Button("Back to the fight (F2)")) m_pendingScene = "DemoScene";
	ImGui::SameLine();
	if (ImGui::Button("Reset positions")) m_pendingScene = "LookDevScene";

	ImGui::SeparatorText("Hits (the real resolver)");
	if (ImGui::Button("Enemy hits player")) FireLookHit(0);
	ImGui::SameLine();
	if (ImGui::Button("Player hits enemy")) FireLookHit(1);
	if (ImGui::Button("Counter (knee)")) FireLookHit(2);
	ImGui::SameLine();
	if (ImGui::Button("Perfect dodge")) FireLookHit(3);
	ImGui::SameLine();
	if (ImGui::Button("Absorbed")) FireLookHit(4);
	ImGui::Checkbox("Repeat", &m_lookRepeat);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(170);
	ImGui::Combo("##type", &m_lookRepeatType, "Enemy hits player\0Player hits enemy\0Counter\0Perfect dodge\0Absorbed\0");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(120);
	ImGui::SliderInt("every (ticks)", &m_lookRepeatTicks, 10, 240);

	ImGui::SeparatorText("HUD layers");
	if (ImGui::Button("Hurt flash")) m_screenFx.PlayHurtFlash(); // debug tool: the verb screenFx.PlayHurtFlash calls
	ImGui::Checkbox("Hold slow motion", &m_lookSlowHold);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(120);
	ImGui::SliderFloat("scale", &m_lookSlowScale, 0.05f, 1.0f);
	ImGui::SliderFloat("Player-down drain preview", &m_lookDrain, 0.0f, 1.0f);

	ImGui::SeparatorText("Look (presets, save)");
	DrawLookFilesUI();

	ImGui::SeparatorText("Camera");
	ImGui::Checkbox("Orbit camera", &m_lookOrbit);
	ImGui::SameLine();
	if (ImGui::Button("Fighter face")) { m_lookOrbit = true; m_lookOrbitTarget = 0; m_lookOrbitDistance = 1.2f; m_lookOrbitHeight = 1.65f; m_lookOrbitPitch = 5.0f; }
	ImGui::SameLine();
	if (ImGui::Button("Monster face")) { m_lookOrbit = true; m_lookOrbitTarget = 1; m_lookOrbitDistance = 3.0f; m_lookOrbitHeight = 3.0f; m_lookOrbitPitch = 5.0f; }
	if (m_lookOrbit)
	{
		ImGui::Combo("Target", &m_lookOrbitTarget, "Player\0Enemy\0");
		ImGui::SliderFloat("Yaw", &m_lookOrbitYaw, -180.0f, 180.0f);
		ImGui::SliderFloat("Pitch", &m_lookOrbitPitch, -30.0f, 70.0f);
		ImGui::SliderFloat("Distance", &m_lookOrbitDistance, 0.5f, 12.0f);
		ImGui::SliderFloat("Look height", &m_lookOrbitHeight, 0.2f, 5.0f);
	}
	ImGui::SeparatorText("Materials & rim");
	DrawMaterialsUI();

	ImGui::SeparatorText("Render debug");
	m_renderer->DrawRenderDebugUI();
	ImGui::End();
}

void DemoScene::DrawMaterialsUI()
{
	// R07: one entry per material slot (each its own shading model); R09: Save writes the character's material file
	std::string& status = m_fileStatus;
	auto slots = [&status](const char* who, MeshRenderer* mesh, const std::function<bool()>& save, bool fromFile)
	{
		if (mesh == nullptr || !ImGui::TreeNode(who)) return;
		if (!fromFile) ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.3f, 1.0f), "material file missing / broken: code defaults shown (Save writes them)");
		for (int s = 0; s < mesh->GetSlotCount(); ++s)
		{
			Material& m = mesh->GetSlotMaterial(s);
			ImGui::PushID(s);
			if (ImGui::TreeNode("slot", "slot %d: %s", s, m.slotName.c_str())) { m.DrawTuningUI(); ImGui::TreePop(); }
			ImGui::PopID();
		}
		if (ImGui::Button("Save material file")) status = save() ? std::string(who) + " materials saved" : std::string(who) + " materials save FAILED";
		ImGui::TreePop();
	};
	if (ActorBody* player = dynamic_cast<ActorBody*>(m_playerBody))
		slots("Player", player->GetLookMesh(), [player] { return player->SaveMaterials(); }, player->MaterialFileLoaded());
	if (m_enemyPtr) slots("Enemy", m_enemyPtr->GetLookMesh(), [this] { return m_enemyPtr->SaveMaterials(); }, m_enemyPtr->MaterialFileLoaded());
	if (m_arenaPtr) slots("Arena", m_arenaPtr->GetLookMesh(), [this] { return m_arenaPtr->SaveMaterials(); }, m_arenaPtr->MaterialFileLoaded());
	if (!m_fileStatus.empty()) ImGui::TextDisabled("%s", m_fileStatus.c_str());
	ImGui::TextDisabled("Material debug views: Render debug > Material view");
}

void DemoScene::DrawLookFilesUI()
{
	// R09: the look is a file. Presets REPLACE the shared profile (unsaved until Save); Reload drops the edits.
	std::vector<std::string>& presets = m_presetFiles; // the folder listing, refreshed by the button
	if (presets.empty() || ImGui::Button("Refresh presets")) presets = m_renderer->ListPresets();
	for (size_t i = 0; i < presets.size(); ++i)
	{
		if (i > 0) ImGui::SameLine();
		std::string label = presets[i].substr(0, presets[i].find('.'));
		if (ImGui::Button(label.c_str())) m_fileStatus = m_renderer->LoadPresetInto(kLookName, presets[i]) ? "preset loaded (not saved)" : "preset FAILED to load";
	}
	if (ImGui::Button("Save look (arena.look.json)")) m_fileStatus = m_renderer->SaveLook(kLookName) ? "look saved" : "look save FAILED";
	ImGui::SameLine();
	if (ImGui::Button("Reload look")) m_fileStatus = m_renderer->ReloadLook(kLookName) ? "look reloaded" : "look file missing / broken: edits kept";
	if (ImGui::Button("Save fight tuning (screen_fx, hit_vfx, stage, arena embers)")) m_fileStatus = m_tune.Save() ? "tuning saved" : "tuning save FAILED";
	ImGui::SameLine();
	if (ImGui::Button("Reload tuning")) m_fileStatus = ReloadTuning();
	if (!m_fileStatus.empty()) ImGui::TextDisabled("%s", m_fileStatus.c_str());
}

std::string DemoScene::ReloadTuning()
{
	m_tune.Load(); // a file's problems are in the log; what could be read is used
	// the cue table was checked against the profiles at load: a reload that drops one is said here, by cue
	const std::vector<std::string> missing = m_director.MissingScreenProfiles();
	if (missing.empty()) return "tuning reloaded";
	std::wstring msg = L"TUNING RELOAD: " + std::to_wstring(missing.size()) + L" cues name a screen profile the file no longer has (they show nothing):\n";
	for (const std::string& m : missing) msg += L"  - " + Debug::ToWideString(m.c_str()) + L"\n";
	Debug::Log(msg);
	return "tuning reloaded, but cues name missing screen profiles (see the log)";
}

void DemoScene::UpdateEmbers(float gameDt)
{
	// a steady trickle: N per second of GAME time (slow motion slows the trickle too), each one a tiny glowing
	// streak rising slowly with a little sideways drift. The particle system's own spark shader + HDR + bloom
	// make them glow; their own random generator keeps the fight's (replayed) randomness untouched.
	DirectX::XMFLOAT3 center{};
	if (!m_tune.embers.isOn || !FightCenter(center)) return;
	m_emberDebt += m_tune.embers.perSecond * gameDt;
	std::uniform_real_distribution<float> random01(0.0f, 1.0f);
	while (m_emberDebt >= 1.0f)
	{
		m_emberDebt -= 1.0f;
		const float angle = random01(m_emberRng) * 6.2831853f, distance = sqrtf(random01(m_emberRng)) * m_tune.embers.radius;
		SparkBurst ember;
		ember.position = { center.x + cosf(angle) * distance, 0.2f + random01(m_emberRng) * m_tune.embers.heightMax, center.z + sinf(angle) * distance };
		ember.direction = { random01(m_emberRng) - 0.5f, 1.0f, random01(m_emberRng) - 0.5f };
		ember.count = 1;
		ember.spread = 0.6f;
		ember.speedMin = m_tune.embers.rise * 0.5f; ember.speedMax = m_tune.embers.rise * 1.5f;
		ember.lifeMin = m_tune.embers.lifeMin; ember.lifeMax = m_tune.embers.lifeMax;
		ember.length = m_tune.embers.length;
		ember.width = m_tune.embers.width;
		ember.color = { m_tune.embers.color.x, m_tune.embers.color.y, m_tune.embers.color.z, 0.8f };
		ember.drag = 0.1f;
		ember.gravityScale = -0.02f; // hot: they rise, barely
		m_particles.Emit(ember);
	}
}

void DemoScene::DrawHud()
{
	ImDrawList* dl = ImGui::GetForegroundDrawList();
	ImFont* font = ImGuiLayer::Get().GetHudFont() != nullptr ? ImGuiLayer::Get().GetHudFont() : ImGui::GetFont();
	const float W = (float)m_width;
	const float H = (float)m_height;
	m_screenFx.DrawHud(dl, W, H); // first: under the HP bars

	auto centeredText = [&](const char* text, float size, float centerY, ImU32 color)
		{
			ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
			dl->AddText(font, size, ImVec2((W - ts.x) * 0.5f, centerY - ts.y * 0.5f), color, text);
		};

	// the gauges (hud.json), hidden on the black screens
	bool introReleased = m_flow == Flow::Intro && m_introStep == IntroStep::Release;
	bool phaseReleased = m_flow == Flow::PhaseChange && m_phaseStep == PhaseStep::Release;
	if (m_flow == Flow::Playing || m_flow == Flow::Victory || m_flow == Flow::PlayerDown || introReleased || phaseReleased)
	{
		const std::string& modeTag = m_status.ModeEffectTag();
		auto isInMode = [&modeTag](const GameObject* actor)
			{
				const IHitReceiver* receiver = dynamic_cast<const IHitReceiver*>(actor);
				return receiver != nullptr && receiver->Effects() != nullptr && receiver->Effects()->HasTag(modeTag);
			};
		m_hudGauges.Draw(dl, W, H, m_rageGauge, isInMode);
	}

	switch (m_flow)
	{
	case Flow::PlayerDown:
	{
		float t = GetPlayerDownProgress();
		float closed;
		if (t < m_lidsHalfEnd)
		{
			float k = t / m_lidsHalfEnd;
			closed = m_lidsHalfOpen * (1.0f - (1.0f - k) * (1.0f - k));
		}
		else if (t < m_lidsHoldEnd)
		{
			closed = m_lidsHalfOpen;
		}
		else
		{
			float k = (t - m_lidsHoldEnd) / (1.0f - m_lidsHoldEnd);
			closed = m_lidsHalfOpen + (1.0f - m_lidsHalfOpen) * (k * k);
		}
		float lid = (H * 0.5f) * closed;
		const float soft = 60.0f; // soft edge so the lid doesn't look like a hard rectangle
		ImU32 black = IM_COL32(0, 0, 0, 255);
		ImU32 clear = IM_COL32(0, 0, 0, 0);

		dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, lid), black);                                          // top lid
		dl->AddRectFilledMultiColor(ImVec2(0, lid), ImVec2(W, lid + soft), black, black, clear, clear);  // its soft edge
		dl->AddRectFilled(ImVec2(0, H - lid), ImVec2(W, H), black);                                      // bottom lid
		dl->AddRectFilledMultiColor(ImVec2(0, H - lid - soft), ImVec2(W, H - lid), clear, clear, black, black);
		break;
	}
	case Flow::Continue:
	{
		dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(0, 0, 0, 255));
		int seconds = (std::max)(0, (int)std::ceil(m_continueCount));
		std::string number = std::to_string(seconds);
		centeredText("CONTINUE?", 40.0f, H * 0.5f - 110.0f, IM_COL32(220, 210, 230, 255));
		centeredText(number.c_str(), 128.0f, H * 0.5f, IM_COL32(255, 255, 255, 255));
		centeredText("R : RETRY", 32.0f, H * 0.5f + 110.0f, IM_COL32(180, 170, 190, 255));
		break;
	}
	case Flow::Victory:
	{
		float a = std::clamp(m_flowTime / 0.5f, 0.0f, 1.0f); // fade the text in over 0.5 s
		centeredText("VICTORY", 112.0f, H * 0.4f, IM_COL32(240, 220, 160, (int)(255 * a)));
		break;
	}
	case Flow::FadeToTitle:
	{
		float a = std::clamp(m_flowTime / m_fadeSeconds, 0.0f, 1.0f);
		centeredText("VICTORY", 112.0f, H * 0.4f, IM_COL32(240, 220, 160, 255));
		dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(0, 0, 0, (int)(255 * a)));
		break;
	}
	default:
		break;
	}
}

// Pushbox: each character is a circle on the floor. If the two circles overlap, push them apart along the
// line between their centres by the overlap. Pushing only along that line = "collide and slide": walking at an
// angle into the enemy slides around it instead of stopping dead. The player is lighter, so it takes most of it.
// The push is a step like any other (StageMover): a wall stops it.
DemoScene::PushTouchedStage DemoScene::ResolveBodyPush(float playerShare)
{
	if (m_playerBody == nullptr || m_enemyPtr == nullptr) return {};
	if (PlayerDead() || m_enemyPtr->IsDead()) return {}; // a body on the floor does not block

	DirectX::XMFLOAT3 p = m_playerBody->transform->GetPosition();
	DirectX::XMFLOAT3 e = m_enemyPtr->transform->GetPosition();
	float dx = p.x - e.x; // enemy -> player
	float dz = p.z - e.z;
	float distance = sqrtf(dx * dx + dz * dz);
	float overlap = m_playerStageBody.radius + m_enemyStageBody.radius - distance;
	if (overlap <= 0.0f) return {};

	// exactly on top of each other: no direction to push along, use the enemy's facing
	float nx = 0.0f, nz = 1.0f;
	if (distance > FLT_EPSILON) { nx = dx / distance; nz = dz / distance; }
	else
	{
		float yawRad = DirectX::XMConvertToRadians(m_enemyPtr->transform->GetRotation().y);
		nx = sinf(yawRad); nz = cosf(yawRad);
	}

	float playerPush = overlap * playerShare;
	float enemyPush = overlap - playerPush;
	p.x += nx * playerPush; p.z += nz * playerPush;
	e.x -= nx * enemyPush;  e.z -= nz * enemyPush;
	PushTouchedStage touched;
	touched.player = StageMover::Move(m_playerBody, p);
	touched.enemy = StageMover::Move(m_enemyPtr, e);
	return touched;
}

// R11c (review 7 R2): the walls win over the body push. A player pinned to a wall can't take his 90% share, so the
// enemy takes what is left instead (and the other way round); before, they sank into each other.
void DemoScene::ResolveWalls()
{
	const PushTouchedStage touched = ResolveBodyPush(m_playerPushShare);
	if (touched.player && !touched.enemy) ResolveBodyPush(0.0f);      // the wall holds him: the enemy moves
	else if (touched.enemy && !touched.player) ResolveBodyPush(1.0f); // the wall holds it: the player moves
	// both held (a corner, or each against its own wall): the walls win, the circles stay overlapped this tick
}

void DemoScene::DrawDebugUI()
{
	if (!ImGuiLayer::Get().IsDebugVisible()) return;

	// F1. Tuning while playing (V unlocks the mouse cursor so the sliders can be dragged).
	ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Tuning (F1)"))
	{
		m_director.DrawTuningUI();
	}
	TesterModes::DrawPanel(m_actors);
	if (ImGui::CollapsingHeader("Camera")) m_main_camera->DrawTuningUI();
	if (!m_lookDev && ImGui::Button("Open look-dev scene (F2)")) m_pendingScene = "LookDevScene";
	if (ImGui::CollapsingHeader("Render debug")) m_renderer->DrawRenderDebugUI();
	if (ImGui::CollapsingHeader("Materials & rim")) DrawMaterialsUI();
	if (ImGui::CollapsingHeader("Look: light, fog, shadows, post (arena.look.json)"))
	{
		DrawLookFilesUI();
		m_look->DrawTuningUI(m_renderer->GetShadowMapSize());
	}
	if (ImGui::CollapsingHeader("Atmosphere: embers (arena.json), sparks and hit VFX (hit_vfx.json)"))
	{
		m_tune.embers.DrawUI();
		m_tune.hitVfx.DrawUI();
	}
	if (ImGui::CollapsingHeader("Intro"))
	{
		ImGui::Checkbox("Play intro (next restart)", &m_playIntro);
		ImGui::SliderFloat("Run-in distance", &m_playerEnterDistance, 1.0f, 15.0f);
		ImGui::SliderFloat("Drop height", &m_dropHeight, 3.0f, 40.0f);
		ImGui::SliderFloat("Drop gravity", &m_dropGravity, 5.0f, 120.0f);
		ImGui::SliderFloat("Land shake seconds", &m_landShakeSeconds, 0.0f, 2.0f);
		ImGui::SliderFloat("Land shake amplitude", &m_landShakeAmplitude, 0.0f, 1.5f);
		ImGui::SliderFloat("Hold before roar", &m_landHoldSeconds, 0.0f, 2.0f);
		ImGui::SliderFloat("Roar FOV", &m_roarFov, 20.0f, 70.0f);
		ImGui::SliderFloat("Roar FOV seconds", &m_roarFovSeconds, 0.05f, 2.0f);
		ImGui::SliderFloat("Roar shake amplitude", &m_roarShakeAmplitude, 0.0f, 1.0f);
		ImGui::SliderFloat("Roar shake ramp-in", &m_roarShakeRampIn, 0.0f, 1.0f);
		ImGui::SliderFloat("Fight roar shake amplitude", &m_fightRoarShakeAmplitude, 0.0f, 0.5f);
		ImGui::SliderFloat("Back to normal seconds", &m_releaseSeconds, 0.1f, 3.0f);
		if (ImGui::Button("Replay intro")) m_pendingScene = "DemoScene";
	}
	if (ImGui::CollapsingHeader("Feedback layers: slow-mo, hurt flash (screen_fx.json)"))
	{
		m_screenFx.DrawDebugUI();
		m_tune.screen.DrawUI();
	}
	if (ImGui::CollapsingHeader("Body push"))
	{
		ImGui::SliderFloat("Player share of the push", &m_playerPushShare, 0.0f, 1.0f); // 1 = the enemy never moves
		m_tune.stage.DrawUI((std::min)(m_playerStageBody.height, m_enemyStageBody.height)); // stage.json: how the bodies meet the arena
	}
	if (ImGui::CollapsingHeader("VFX effects") && m_playerBody && m_enemyPtr)
	{
		m_vfx.DrawDebugUI([this]
			{
				// at the player's chest, toward the enemy (a test hit / a test fire at his feet)
				VfxContext ctx;
				const DirectX::XMFLOAT3 p = m_playerBody->transform->GetPosition(), e = m_enemyPtr->transform->GetPosition();
				const float dx = e.x - p.x, dz = e.z - p.z, len = sqrtf(dx * dx + dz * dz);
				ctx.position = { p.x + (len > 1e-4f ? dx / len : 0.0f) * 0.8f, p.y + 1.3f, p.z + (len > 1e-4f ? dz / len : 0.0f) * 0.8f };
				ctx.direction = len > 1e-4f ? DirectX::XMFLOAT3{ dx / len, 0.0f, dz / len } : DirectX::XMFLOAT3{ 0, 0, 1 };
				return ctx;
			});
	}
	if (ImGui::CollapsingHeader("Enemy") && m_enemyPtr != nullptr) m_enemyPtr->DrawTuningUI();
	if (ImGui::CollapsingHeader("Arena") && m_arenaPtr != nullptr) m_arenaPtr->DrawTuningUI();

	if (ImGui::CollapsingHeader("Debug draw"))
	{
		ImGui::Checkbox("Show hitboxes", &m_showHitboxes);
		ImGui::BeginDisabled(!m_showHitboxes);
		ImGui::Checkbox("Player", &m_showPlayerBoxes);
		ImGui::SameLine();
		ImGui::Checkbox("Enemy", &m_showEnemyBoxes);
		ImGui::EndDisabled();
	}

	ImGui::End();

	if (m_lookDev) DrawLookDevUI(); // its own window
}

float DemoScene::GetPlayerDownProgress() const
{
	if (m_flow == Flow::PlayerDown) return std::clamp(m_flowTime / m_playerDownSeconds, 0.0f, 1.0f);
	if (m_flow == Flow::Continue) return 1.0f; // stays gray behind the CONTINUE screen
	return 0.0f;
}

void DemoScene::Dispose()
{
	// Everything Init creates must go, so SetScene("DemoScene") (restart) starts clean, without duplicates.
	m_objects.clear();
	m_main_camera.reset();
	m_skybox.reset();
	m_camera = nullptr;
	m_playerBody = nullptr;
	m_playerScript = nullptr;
	m_hudGauges.Clear();
	m_actors.clear();
	m_enemyPtr = nullptr;
	m_arenaPtr = nullptr;
	m_director.SetCamera(nullptr);
	m_director.SetParticles(nullptr);
	m_director.SetVfx(nullptr, nullptr);
	m_director.SetScreenFx(nullptr);
	m_director.SetAura(nullptr);
	m_screenFx.Reset();
	m_aura.Reset();
	m_vfx.StopAll();
	m_particles.Clear();
	m_director.Reset();
}

// D-02: input -> each actor's behavior, before the timelines run. ClockSteps: frames each clock advanced this tick
// (world = GameTime's curve, owner = the actor's own channel: the curve, or 1x while it is off the curve).
void DemoScene::UpdateActors(float realDeltaTime)
{
	const float world = GameTime::CurveScale();
	for (std::unique_ptr<ActorRuntime>& actor : m_actors)
	{
		// owner = the actor's own channel (1x while the world is slowed for its Fury, else the curve)
		GameTime::Scope scope(actor->body);
		const float scale = GameTime::GetTimeScale();
		const ClockSteps steps{ 1.0f, world, scale };
		const TimelinePlaylist* playlist = actor->body != nullptr ? actor->body->GetComponent<TimelinePlaylist>() : nullptr;
		actor->Tick(&InputManager::Get(), playlist != nullptr && playlist->IsFrozen(), steps, realDeltaTime * scale);
	}
}

// the player's numbers come from its attributes (the Status resolver writes them); no player = full, alive
float DemoScene::PlayerHpRatio() const
{
	IHitReceiver* body = dynamic_cast<IHitReceiver*>(m_playerBody);
	ActorStats* attrs = body != nullptr ? body->Stats() : nullptr;
	const int hp = attrs != nullptr ? attrs->Find("hp") : -1;
	return hp >= 0 && attrs->Max(hp) > 0.0f ? attrs->Value(hp) / attrs->Max(hp) : 1.0f;
}

// an actor id from the data (hud.json) to its body in this fight; the enemy's body is still the C++ Enemy
GameObject* DemoScene::FindActorBody(const std::string& actorId) const
{
	if (actorId == FightCast::kEnemyActorId) return m_enemyPtr;
	for (const std::unique_ptr<ActorRuntime>& actor : m_actors) if (actor->id == actorId) return actor->body;
	return nullptr;
}

// an actor's body cylinder from its stats; a height that doesn't stand clear of the stage's step would switch the
// walls off for that body, so it is raised to the least that works (logged)
StageBody DemoScene::StageBodyOf(const ActorRuntime& actor) const
{
	StageBody body;
	const int radius = actor.stats.Find("bodyRadius"), height = actor.stats.Find("bodyHeight");
	if (radius < 0 || height < 0)
		Debug::Log(Debug::ToWideString(("DemoScene: actor \"" + actor.id + "\" has no bodyRadius / bodyHeight stats: its body is " +
			std::to_string(body.radius) + " x " + std::to_string(body.height) + " m\n").c_str()));
	if (radius >= 0) body.radius = actor.stats.Value(radius);
	if (height >= 0) body.height = actor.stats.Value(height);
	const float lowest = m_tune.stage.stepHeight + StageCollisionTuning::kMinBodyAboveStep;
	if (body.height < lowest)
	{
		Debug::Log(Debug::ToWideString(("DemoScene: actor \"" + actor.id + "\" bodyHeight is below the stage's step + 0.1 m: raised to " +
			std::to_string(lowest) + " m so walls still stop it\n").c_str()));
		body.height = lowest;
	}
	return body;
}

bool DemoScene::PlayerDead() const
{
	return m_playerBody != nullptr && PlayerHpRatio() <= 0.0f;
}

bool DemoScene::FightCenter(DirectX::XMFLOAT3& out) const
{
	if (m_playerBody != nullptr && m_enemyPtr != nullptr)
	{
		const DirectX::XMFLOAT3 a = m_playerBody->transform->GetPosition(), b = m_enemyPtr->transform->GetPosition();
		out = { (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f };
		return true;
	}
	GameObject* one = m_playerBody != nullptr ? m_playerBody : (GameObject*)m_enemyPtr;
	if (one == nullptr) return false;
	out = one->transform->GetPosition();
	return true;
}
