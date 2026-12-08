#include "DemoScene.h"
#include "../../Engine/Core/Renderer.h"
#include "../../Engine/Component/BaseCollider.h"
#include "../../Engine/Component/Collider.h"
#include "../../Engine/Component/TimelinePlaylist.h"
#include "../Actor/Runtime/Actor.h"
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
#include "ActorSpawner.h"
#include "../Actor/Body/ActorBody.h"
#include "../Actor/Body/BodyMotor.h"
#include "../GameObject/HitMotion.h"
#include "../GameObject/ArenaMover.h"
#include "../GameObject/IHitReceiver.h"
#include "EventResolver.h"
#include "TesterModes.h"
#include <functional>
#include <random>
#include <algorithm>
#include <cmath>

static std::string s_headlessWhyNot;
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
	std::string effects;
	if (a != nullptr)
		for (const EffectSet::Active& e : a->effects.ActiveEffects())
			if (e.stacks > 0) effects += std::string(effects.empty() ? "" : ",") + "\"" + (*a->effects.Defs())[e.def].id + "\":" + std::to_string(e.stacks);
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
static std::string HeadlessHitsJson(const std::vector<HitResult>& hits, GameObject* playerBody, ActorBody* enemy)
{
	static const char* kHit[] = { "None", "Normal", "Absorbed", "Counter", "PerfectDodge" };
	std::string text;
	for (const HitResult& r : hits)
	{
		if (r.type == HitType::None) continue;
		const char* victim = r.victim == playerBody && playerBody != nullptr ? "Player" : r.victim == enemy ? "Enemy" : "Other";
		text += std::string(text.empty() ? "\"" : ",\"") + kHit[(int)r.type] + ":" + victim + "\"";
	}
	return text;
}
static void HeadlessLogTick(const std::string& player, const std::string& hits, ActorBody* e)
{
	char enemy[512] = "null";
	if (e != nullptr)
	{
		const DirectX::XMFLOAT3 ep = e->transform->GetPosition();
		snprintf(enemy, sizeof(enemy), "{\"state\":\"%s\",\"pos\":[%.4f,%.4f,%.4f],\"yaw\":%.4f,\"hp\":%d,\"stagger\":%d,\"frame\":%.4f}",
			e->HeadlessStateName(), ep.x, ep.y, ep.z, e->transform->GetRotation().y, e->HeadlessHp(), e->HeadlessStagger(), e->HeadlessFrame());
	}
	char line[1024];
	snprintf(line, sizeof(line), "{\"tick\":%d,\"input\":[%s],\"player\":%s,\"enemy\":%s,\"timescale\":%.4f,\"hits\":[%s]",
		Headless::Tick(), Headless::PressedText().c_str(), player.c_str(), enemy, GameTime::GetTimeScale(), hits.c_str());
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
	m_look = &m_renderer->Look(kLookName);
	m_HitboxDebugRenderer.Init(device, L"Engine/Shader/");
	InitEffects(device);
	InitCamera(device);
	InitSkybox(device);
	InitArena(device);
	m_status.Load(ActorSpawner::kStatusPath);
	SpawnActors(device);
	m_status.CheckActors(m_actors);
	ConnectCamera();
	ConnectEnemy();
	m_vfx.StopAll();
	SetUpCutscenes();
	InitDirector();
	InitTestTools();
	m_status.SetEventBus(&m_eventBus);
	InitHud();
	StartFlow();
}

void DemoScene::InitEffects(ID3D11Device* device)
{
	m_particles.Init(device, L"Engine/Shader/");
	m_particles.emissive = m_tune.hitVfx.sparkEmissive;
	m_vfx.Init(device, &m_particles, "Game/Assets/Vfx/");
	m_screenFx.SetTuning(&m_tune.screen);
	m_screenFx.Reset();
	m_aura.SetVfx(&m_vfx);
	m_aura.Load(kAuraPath);
}

void DemoScene::InitCamera(ID3D11Device* device)
{
	m_main_camera = std::make_unique<MainCamera>();
	m_main_camera->Init(device);
	m_main_camera->LoadTuning(kCameraPath);
	m_camera = m_main_camera->GetComponent<CameraComponent>();
}

void DemoScene::InitSkybox(ID3D11Device* device)
{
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
}

void DemoScene::InitArena(ID3D11Device* device)
{
	m_arena = std::make_unique<Arena>();
	m_arena->Init(device);
	m_arenaPtr = m_arena.get();
	m_objects.push_back(std::move(m_arena));
}

void DemoScene::SpawnActors(ID3D11Device* device)
{
	m_playerBody = nullptr;
	m_playerScript = nullptr;
	m_enemyPtr = nullptr;
	ActorSpawner spawner;
	spawner.Build(device, m_status.DamageSignalIds());
	for (ActorSpawner::Member& member : spawner.members)
	{
		ActorBody* body = member.body.get();
		body->transform->SetPosition(m_playerSpawnPoint.x, m_playerSpawnPoint.y, m_playerSpawnPoint.z);
		const float scale = body->DefaultScale();
		body->transform->SetScale(scale, scale, scale);
		body->Motor()->SetCamera(m_camera);
		body->SetVfx(&m_vfx);
		member.actor->behavior.Start();
		if (member.actor->id == kPlayerActorId)
		{
			m_playerBody = body;
			m_playerArenaCollider = ArenaColliderOf(*member.actor);
			body->GetComponent<ArenaMover>()->SetArena(&m_arenaPtr->GetCollision(), &m_tune.stage, &m_playerArenaCollider);
			BodyMotor* motor = body->Motor();
			m_playerScript = [motor](bool scripted, DirectX::XMFLOAT3 move) { motor->SetScripted(scripted, move); };
		}
		m_actors.push_back(std::move(member.actor));
		m_objects.push_back(std::move(member.body));
	}

	if (spawner.enemyActor == nullptr) Debug::Log(L"DemoScene: no \"" + Debug::ToWideString(ActorSpawner::kEnemyActorId) + L"\" actor in " + Debug::ToWideString(ActorSpawner::kActorsFolder) + L": the fight has no enemy\n");
	else if (spawner.enemy != nullptr)
	{
		m_enemy = std::move(spawner.enemy);
		m_enemy->Init(device);
		spawner.enemyActor->behavior.Start();
		m_enemy->SetVfx(&m_vfx);
		const float scale = m_enemy->DefaultScale();
		m_enemy->transform->SetScale(scale, scale, scale);
		m_enemy->transform->SetPosition(5.0f, 0.0f, 5.0f);
		m_enemyArenaCollider = ArenaColliderOf(*spawner.enemyActor);
		m_enemyActor = std::move(spawner.enemyActor);
		m_enemy->GetComponent<ArenaMover>()->SetArena(&m_arenaPtr->GetCollision(), &m_tune.stage, &m_enemyArenaCollider);
		m_enemyPtr = m_enemy.get();
		m_objects.push_back(std::move(m_enemy));
	}
}

void DemoScene::ConnectCamera()
{
	m_main_camera->SetTargets(m_playerBody, m_enemyPtr);
	m_main_camera->SetCollisionWorld(&m_arenaPtr->GetCollision());
	m_main_camera->SetEnemyBody(m_enemyArenaCollider.radius, m_enemyArenaCollider.height);
	if (ActorBody* player = dynamic_cast<ActorBody*>(m_playerBody))
	{
		BodyMotor* motor = player->Motor();
		motor->SetLockTarget(m_enemyPtr);
		m_main_camera->SetLockSource([motor] { return motor->IsLockedOn(); });
	}
}

void DemoScene::ConnectEnemy()
{
	if (m_enemyPtr == nullptr) return;
	if (!m_lookDev) m_enemyPtr->SetTarget(m_playerBody);
	m_enemyPtr->SetParticles(&m_particles);
	m_enemyPtr->SetDirectorInbox(&m_director.Inbox());
}

void DemoScene::InitDirector()
{
	m_director.SetCamera(m_main_camera.get());
	m_director.SetParticles(&m_particles);
	m_director.SetVfx(&m_vfx, &m_tune.hitVfx);
	m_director.SetScreenFx(&m_screenFx);
	m_director.SetAura(&m_aura);
	m_director.SetEventNames(m_enemyPtr != nullptr ? m_enemyPtr->DirectorEventNames() : EnemyAttackEvents::Names{});
	m_director.SetRefusedSources(m_enemyPtr != nullptr ? m_enemyPtr->RefusedAttacks() : ActorBody::AttackNamesOf(ActorSpawner::kEnemyActorId, std::string(ActorSpawner::kActorsFolder) + ActorSpawner::kEnemyActorId + ".actor.json"));
	m_director.SetCutscenes(&m_cutscenes);
	m_director.Load(kDirectorPath);
	m_director.Reset();
	for (auto& actor : m_actors) actor->directorInbox = &m_director.Inbox();
}

void DemoScene::InitTestTools()
{
	Headless::RefuseFlagProblems(TesterModes::Apply(m_actors));
	if (Headless::TraceOn())
		for (auto& actor : m_actors) { actor->behavior.SetTrace(true); actor->behavior.SetTraceSink(&s_headlessWhyNot); }
	m_lookTick = 0;
	if (m_lookDev && !ImGuiLayer::Get().IsDebugVisible()) ImGuiLayer::Get().ToggleDebug();
}

void DemoScene::InitHud()
{
	m_rageGauge.Load(kRageGaugePath);
	m_hudGauges.Load(kHudPath);
	m_hudGauges.Build(m_eventBus, [this](const std::string& actorId) { return FindActorBody(actorId); });
}

void DemoScene::StartFlow()
{
	m_flow = Flow::Playing;
	m_flowTime = 0.0f;
	m_pendingScene.clear();
	m_enemyWasRoaring = false;
	if (!Headless::Active() && m_playIntro && !m_lookDev && m_playerBody != nullptr && m_enemyPtr != nullptr && m_cutscenes.Has("intro"))
	{
		m_cutscenes.Play("intro");
		ChangeFlow(Flow::Cutscene);
	}
	else if (m_playerBody == nullptr && m_enemyPtr != nullptr)
	{
		m_main_camera->BeginCinematic();
		m_main_camera->SetCinematicShot({ m_playerSpawnPoint.x, m_playerSpawnPoint.y + m_playerArenaCollider.height, m_playerSpawnPoint.z }, m_enemyPtr, m_enemyArenaCollider.height * 0.5f, 0.0f);
	}
}

void DemoScene::Update(uint64_t deltaTime)
{
	const float realDeltaTime = deltaTime / 1000000.0f;
	UpdateTestTools();
	const float gameDeltaTime = realDeltaTime * GameTime::GetTimeScale();
	UpdateBehaviors(realDeltaTime);
	UpdateBodies(realDeltaTime);
	ResolveArenaWalls();
	UpdateCamera(realDeltaTime);
	FadeBodiesNearCamera();
	ResolveHits();
	UpdateDirector(realDeltaTime);
	UpdateHitMotion(realDeltaTime);
	UpdateEffects(realDeltaTime, gameDeltaTime);
	UpdateFlow(realDeltaTime);
	FinishTick();
}

void DemoScene::UpdateTestTools()
{
	s_headlessWhyNot.clear();
	if (Headless::Active())
	{
		std::string forced = Headless::TakeEnemyAttack();
		if (!forced.empty() && m_enemyPtr != nullptr) m_enemyPtr->ForceNextAttack(forced);
	}
	if (m_lookDev) UpdateLookDev();
	if (InputManager::Get().IsKeyPressed(VK_F1)) ImGuiLayer::Get().ToggleDebug();
	if (const int key = m_enemyPtr != nullptr ? m_enemyPtr->RepeatAttackKey() : -1; key >= 0 && InputManager::Get().IsKeyPressed(key)) m_enemyPtr->CycleRepeatAttack();
}

void DemoScene::UpdateBodies(float realDeltaTime)
{
	UpdateObjectsOnChannels(realDeltaTime);
}

void DemoScene::UpdateCamera(float realDeltaTime)
{
	bool roaring = m_enemyPtr != nullptr && m_enemyPtr->IsRoaring();
	if (roaring && !m_enemyWasRoaring && m_flow == Flow::Playing)
		m_main_camera->Shake(2.0f, m_fightRoarShakeAmplitude, 0.6f, m_roarShakeRampIn);
	m_enemyWasRoaring = roaring;
	m_main_camera->SetEnemyBody(m_enemyArenaCollider.radius, m_enemyArenaCollider.height);
	m_main_camera->SetAspect(m_height > 0 ? (float)m_width / (float)m_height : 1.0f);
	m_main_camera->Update(realDeltaTime);
}

void DemoScene::FadeBodiesNearCamera()
{
	if (MeshRenderer* mesh = m_playerBody != nullptr ? m_playerBody->GetComponent<MeshRenderer>() : nullptr)
		mesh->SetFade(m_main_camera->OcclusionFade(m_playerBody->transform->GetPosition(), m_playerArenaCollider.radius, m_playerArenaCollider.height));
	if (m_enemyPtr != nullptr && m_enemyPtr->GetLookMesh()) m_enemyPtr->GetLookMesh()->SetFade(m_main_camera->OcclusionFade(m_enemyPtr->transform->GetPosition(), m_enemyArenaCollider.radius, m_enemyArenaCollider.height));
}

void DemoScene::ResolveHits()
{
	m_hits = EventResolver::Resolve(GetComponents<Collider>());
	m_status.DecayMeters(m_actors);
	const std::vector<DamageEvent> damageEvents = m_status.Resolve(m_hits);
	m_director.Resolve(m_hits, damageEvents);
}

void DemoScene::UpdateDirector(float realDeltaTime)
{
	m_director.Update(realDeltaTime);
}

void DemoScene::UpdateHitMotion(float realDeltaTime)
{
	for (std::unique_ptr<GameObject>& obj : m_objects)
		if (HitMotion* motion = obj->GetComponent<HitMotion>()) motion->Advance(realDeltaTime, realDeltaTime * GameTime::ScaleOf(obj.get()));
}

void DemoScene::UpdateEffects(float realDeltaTime, float gameDeltaTime)
{
	UpdateEmbers(gameDeltaTime);
	m_aura.Update();
	m_vfx.Update(gameDeltaTime);
	m_particles.Update(gameDeltaTime, realDeltaTime);
	m_screenFx.Update(realDeltaTime);
	m_rageGauge.Update(realDeltaTime);
}

void DemoScene::FinishTick()
{
	if (Headless::Active()) HeadlessLogTick(HeadlessPlayerJson(m_playerBody, m_actors), HeadlessHitsJson(m_hits, m_playerBody, m_enemyPtr), m_enemyPtr);
	if (!m_pendingScene.empty()) SceneManager::GetInstance().SetScene(m_pendingScene);
}

void DemoScene::UpdateFlow(float deltaTime)
{
	m_flowTime += deltaTime;

	switch (m_flow)
	{
	case Flow::Cutscene:
		if (SkipPressed() && !m_cutscenes.InRelease()) m_cutscenes.Skip();
		else if (m_cutscenes.Update(deltaTime)) ChangeFlow(Flow::Playing);
		break;
	case Flow::Playing:
		if (PlayerDead())
		{
			m_cutscenes.Stop();
			ChangeFlow(Flow::PlayerDown);
			if (m_enemyPtr != nullptr) m_enemyPtr->SetTarget(nullptr);
		}
		else if (m_cutscenes.IsPlaying())
		{
			ChangeFlow(Flow::Cutscene);
		}
		else if (m_enemyPtr != nullptr && m_enemyPtr->AtPhaseLine())
		{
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
		if (InputManager::Get().IsKeyPressed('R') || InputManager::Get().GetPad().IsPressed(PadButton::Options))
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

bool DemoScene::SkipPressed()
{
	return InputManager::Get().IsKeyPressed(VK_RETURN) || InputManager::Get().GetPad().IsPressed(PadButton::Options);
}

void DemoScene::SetUpCutscenes()
{
	CutsceneStage stage;
	stage.camera = m_main_camera.get();
	stage.player = m_playerBody;
	stage.enemy = m_enemyPtr;
	stage.aura = &m_aura;
	stage.vfx = &m_vfx;
	stage.status = &m_status;
	stage.playerScript = m_playerScript;
	stage.playerSpawnPoint = m_playerSpawnPoint;
	stage.enemySpawnPoint = m_enemySpawnPoint;
	m_cutscenes.SetStage(stage);
	m_cutscenes.Load();
}

void DemoScene::Draw(uint64_t deltaTime)
{
	float drain = std::clamp(GetPlayerDownProgress() / m_drainEnd, 0.0f, 1.0f);
	if (m_lookDev && m_lookDrain > 0.0f) drain = m_lookDrain;

	FrameView view;
	view.view = m_camera->GetShaderViewMatrix();
	view.projection = m_camera->GetProjectionMatrix(m_width, m_height);
	view.cameraPos = m_main_camera->transform->GetPosition();
	view.nearZ = m_camera->GetNearZ();
	view.farZ = m_camera->GetFarZ();
	view.look = m_look;
	view.saturation = (std::min)(1.0f - drain, m_screenFx.Saturation());
	view.sky = m_skybox.get();
	view.echo = m_screenFx.Echo();
	if (DirectX::XMFLOAT3 center{}; FightCenter(center))
	{
		view.hasFocus = true;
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
	if (m_lookSlowHold) GameTime::SetTimeScale(m_lookSlowScale);
	else if (m_lookSlowWasHolding) GameTime::SetTimeScale(1.0f);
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
		m_main_camera->SetCinematicShot(eye, target, m_lookOrbitHeight, 0.0f);
	}
	else if (m_lookOrbitWas) m_main_camera->EndCinematic(0.3f, 0.0f);
	m_lookOrbitWas = m_lookOrbit && target != nullptr;
}

void DemoScene::FireLookHit(int type)
{
	if (m_playerBody == nullptr || m_enemyPtr == nullptr) return;
	HitResult r{};
	switch (type)
	{
	case 0: r = { m_enemyPtr, m_playerBody, HitType::Normal }; break;
	case 1: r = { m_playerBody, m_enemyPtr, HitType::Normal }; break;
	case 2: r = { m_playerBody, m_enemyPtr, HitType::Counter }; break;
	case 3: r = { m_enemyPtr, m_playerBody, HitType::PerfectDodge }; break;
	default: r = { m_playerBody, m_enemyPtr, HitType::Absorbed }; break;
	}
	m_director.Resolve({ r }, {});
	if (type == 0) m_screenFx.PlayHurtFlash();
}

void DemoScene::DrawLookDevUI()
{
	const ImGuiViewport* vp = ImGui::GetMainViewport();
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
	if (ImGui::Button("Hurt flash")) m_screenFx.PlayHurtFlash();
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
	std::vector<std::string>& presets = m_presetFiles;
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
	m_tune.Load();
	m_particles.emissive = m_tune.hitVfx.sparkEmissive;
	const std::vector<std::string> missing = m_director.MissingScreenProfiles();
	if (missing.empty()) return "tuning reloaded";
	std::wstring msg = L"TUNING RELOAD: " + std::to_wstring(missing.size()) + L" cues name a screen profile the file no longer has (they show nothing):\n";
	for (const std::string& m : missing) msg += L"  - " + Debug::ToWideString(m.c_str()) + L"\n";
	Debug::Log(msg);
	return "tuning reloaded, but cues name missing screen profiles (see the log)";
}

void DemoScene::UpdateEmbers(float gameDt)
{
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
		ember.gravityScale = -0.02f;
		m_particles.Emit(ember);
	}
}

void DemoScene::DrawHud()
{
	ImDrawList* dl = ImGui::GetForegroundDrawList();
	ImFont* font = ImGuiLayer::Get().GetHudFont() != nullptr ? ImGuiLayer::Get().GetHudFont() : ImGui::GetFont();
	const float W = (float)m_width;
	const float H = (float)m_height;
	m_screenFx.DrawHud(dl, W, H);

	auto centeredText = [&](const char* text, float size, float centerY, ImU32 color)
		{
			ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
			dl->AddText(font, size, ImVec2((W - ts.x) * 0.5f, centerY - ts.y * 0.5f), color, text);
		};

	const bool cutsceneReleased = m_flow == Flow::Cutscene && m_cutscenes.InRelease();
	if (m_flow == Flow::Playing || m_flow == Flow::Victory || m_flow == Flow::PlayerDown || cutsceneReleased)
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
		const float soft = 60.0f;
		ImU32 black = IM_COL32(0, 0, 0, 255);
		ImU32 clear = IM_COL32(0, 0, 0, 0);

		dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, lid), black);
		dl->AddRectFilledMultiColor(ImVec2(0, lid), ImVec2(W, lid + soft), black, black, clear, clear);
		dl->AddRectFilled(ImVec2(0, H - lid), ImVec2(W, H), black);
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
		float a = std::clamp(m_flowTime / 0.5f, 0.0f, 1.0f);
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

DemoScene::PushTouchedArena DemoScene::ResolveBodyPush(float playerShare)
{
	if (m_playerBody == nullptr || m_enemyPtr == nullptr) return {};
	if (PlayerDead() || m_enemyPtr->IsDead()) return {};

	DirectX::XMFLOAT3 p = m_playerBody->transform->GetPosition();
	DirectX::XMFLOAT3 e = m_enemyPtr->transform->GetPosition();
	float dx = p.x - e.x;
	float dz = p.z - e.z;
	float distance = sqrtf(dx * dx + dz * dz);
	float overlap = m_playerArenaCollider.radius + m_enemyArenaCollider.radius - distance;
	if (overlap <= 0.0f) return {};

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
	PushTouchedArena touched;
	touched.player = ArenaMover::Move(m_playerBody, p);
	touched.enemy = ArenaMover::Move(m_enemyPtr, e);
	return touched;
}

void DemoScene::ResolveArenaWalls()
{
	const PushTouchedArena touched = ResolveBodyPush(m_playerPushShare);
	if (touched.player && !touched.enemy) ResolveBodyPush(0.0f);
	else if (touched.enemy && !touched.player) ResolveBodyPush(1.0f);
}

void DemoScene::DrawDebugUI()
{
	if (!ImGuiLayer::Get().IsDebugVisible()) return;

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
		m_particles.emissive = m_tune.hitVfx.sparkEmissive;
	}
	if (ImGui::CollapsingHeader("Intro"))
	{
		ImGui::Checkbox("Play intro (next restart)", &m_playIntro);
		ImGui::TextDisabled("its steps and numbers: Game/Assets/Cutscenes/intro.cutscene (phase2.cutscene: the phase change)");
		if (ImGui::Button("Reload cutscenes")) m_cutscenes.Load();
		ImGui::SameLine();
		if (ImGui::Button("Replay intro")) m_pendingScene = "DemoScene";
		ImGui::SliderFloat("Fight roar shake amplitude", &m_fightRoarShakeAmplitude, 0.0f, 0.5f);
		ImGui::SliderFloat("Fight roar shake ramp-in", &m_roarShakeRampIn, 0.0f, 1.0f);
	}
	if (ImGui::CollapsingHeader("Feedback layers: slow-mo, hurt flash (screen_fx.json)"))
	{
		m_screenFx.DrawDebugUI();
		m_tune.screen.DrawUI();
	}
	if (ImGui::CollapsingHeader("Body push"))
	{
		ImGui::SliderFloat("Player share of the push", &m_playerPushShare, 0.0f, 1.0f);
		m_tune.stage.DrawUI((std::min)(m_playerArenaCollider.height, m_enemyArenaCollider.height));
	}
	if (ImGui::CollapsingHeader("VFX effects") && m_playerBody && m_enemyPtr)
	{
		m_vfx.DrawDebugUI([this]
			{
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

	if (m_lookDev) DrawLookDevUI();
}

float DemoScene::GetPlayerDownProgress() const
{
	if (m_flow == Flow::PlayerDown) return std::clamp(m_flowTime / m_playerDownSeconds, 0.0f, 1.0f);
	if (m_flow == Flow::Continue) return 1.0f;
	return 0.0f;
}

void DemoScene::Dispose()
{
	m_objects.clear();
	m_main_camera.reset();
	m_skybox.reset();
	m_camera = nullptr;
	m_playerBody = nullptr;
	m_playerScript = nullptr;
	m_hudGauges.Clear();
	m_actors.clear();
	m_enemyActor.reset();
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

void DemoScene::UpdateBehaviors(float realDeltaTime)
{
	const float world = GameTime::CurveScale();
	for (std::unique_ptr<ActorRuntime>& actor : m_actors)
	{
		GameTime::Scope scope(actor->body);
		const float scale = GameTime::GetTimeScale();
		const ClockSteps steps{ 1.0f, world, scale };
		const TimelinePlaylist* playlist = actor->body != nullptr ? actor->body->GetComponent<TimelinePlaylist>() : nullptr;
		actor->Tick(&InputManager::Get(), playlist != nullptr && playlist->IsFrozen(), steps, realDeltaTime * scale);
	}
}

float DemoScene::PlayerHpRatio() const
{
	IHitReceiver* body = dynamic_cast<IHitReceiver*>(m_playerBody);
	ActorStats* attrs = body != nullptr ? body->Stats() : nullptr;
	const int hp = attrs != nullptr ? attrs->Find("hp") : -1;
	return hp >= 0 && attrs->Max(hp) > 0.0f ? attrs->Value(hp) / attrs->Max(hp) : 1.0f;
}

GameObject* DemoScene::FindActorBody(const std::string& actorId) const
{
	if (actorId == ActorSpawner::kEnemyActorId) return m_enemyPtr;
	for (const std::unique_ptr<ActorRuntime>& actor : m_actors) if (actor->id == actorId) return actor->body;
	return nullptr;
}

ArenaCollider DemoScene::ArenaColliderOf(const ActorRuntime& actor) const
{
	ArenaCollider body;
	const int radius = actor.stats.Find("bodyRadius"), height = actor.stats.Find("bodyHeight");
	if (radius < 0 || height < 0)
		Debug::Log(Debug::ToWideString(("DemoScene: actor \"" + actor.id + "\" has no bodyRadius / bodyHeight stats: its body is " +
			std::to_string(body.radius) + " x " + std::to_string(body.height) + " m\n").c_str()));
	if (radius >= 0) body.radius = actor.stats.Value(radius);
	if (height >= 0) body.height = actor.stats.Value(height);
	const float lowest = m_tune.stage.stepHeight + ArenaCollisionTuning::kMinBodyAboveStep;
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
