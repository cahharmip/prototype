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
#include "../../Engine/Core/PostProcess.h"
#include "../../Engine/Core/GpuProfiler.h"
#include <random>
#include <algorithm>
#include <cmath>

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
	// Main camera
	m_main_camera = std::make_unique<MainCamera>();
	m_main_camera->Init(device);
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

	// opaque arena BEFORE the alpha-blended floor + blob shadow: blended things must draw over what is already there
	m_arena = std::make_unique<Arena>();
	m_arena->Init(device);
	m_arenaPtr = m_arena.get();
	m_objects.push_back(std::move(m_arena));

	m_floor = std::make_unique<Floor>();
	m_floor->Init(device);
	m_objects.push_back(std::move(m_floor));

	//std::random_device rd;
	//std::mt19937 gen(rd());
	//int testloadbalance_player_amount = 1; //200 is the limit that make frame rate drop noticable.
	//std::uniform_int_distribution<int> distr(0, testloadbalance_player_amount);

	Player* playerPtr = nullptr;
	m_player = std::make_unique<Player>();
	m_player->Init(device);
	m_player->transform->SetPosition(0.0f, 0.0f, 0.0f);
	m_player->transform->SetScale(0.01f, 0.01f, 0.01f);
	m_player->SetCamera(m_camera);
	playerPtr = m_player.get();
	m_objects.push_back(std::move(m_player));

	m_enemy = std::make_unique<Enemy>();
	m_enemy->Init(device);
	m_enemy->transform->SetScale(0.02f, 0.02f, 0.02f);
	m_enemy->transform->SetPosition(5.0f, 0.0f, 5.0f);
	Enemy* enemyPtr = m_enemy.get();
	m_objects.push_back(std::move(m_enemy));

	m_main_camera->SetTargets(playerPtr, enemyPtr);
	m_main_camera->SetLockSource([playerPtr] { return playerPtr->IsLockedOn(); });
	playerPtr->SetLockTarget(enemyPtr);
	if (!m_lookDev) enemyPtr->SetTarget(playerPtr); // look-dev: no target -> the enemy stays in Idle
	enemyPtr->SetParticles(&m_particles);

	m_scenarioResolver.SetCamera(m_main_camera.get());
	m_scenarioResolver.SetParticle(&m_particles);
	m_scenarioResolver.Reset();

	m_playerPtr = playerPtr;
	m_enemyPtr = enemyPtr;
	m_flow = Flow::Playing;
	m_flowTime = 0.0f;
	m_pendingScene.clear();
	m_enemyWasRoaring = false;
	m_slowClarity = 0.0f;
	m_lastPlayerHp = 1.0f;
	m_hurtFlashAge = -1;
	if (m_playIntro && !m_lookDev) StartIntro();
	m_lookTick = 0;
	if (m_lookDev && !ImGuiLayer::Get().IsDebugVisible()) ImGuiLayer::Get().ToggleDebug(); // the panel is the point

	m_blobShadow = std::make_unique<BlobShadow>();
	m_blobShadow->Init(device);
	m_blobShadow->SetTarget(playerPtr);
	m_blobPtr = m_blobShadow.get();
	m_shadow.Init(device);
	m_objects.push_back(std::move(m_blobShadow)); // pushed last so alpha-blended shadow draws over the opaque floor/player

	// Directinal light
	m_directional_light = std::make_unique<DirectionalLight>();
	m_directional_light->Init(device);
	m_light = m_directional_light->GetComponent<LightComponent>();

}

void DemoScene::Update(uint64_t deltaTime)
{
	float dT_f = deltaTime / 1000000.0f;
	if (m_lookDev) UpdateLookDev(); // before gameDt: the slow-mo hold sets the time scale for this tick
	float gameDt = dT_f * GameTime::GetTimeScale();
	UpdateObjects(gameDt);
	ResolveBodyPush(); // after everyone moved, before the camera and the hit checks read the positions
	bool roaring = m_enemyPtr->IsRoaring();
	if (roaring && !m_enemyWasRoaring && m_flow == Flow::Playing)
		m_main_camera->Shake(2.0f, m_fightRoarShakeAmplitude, 0.6f, m_roarShakeRampIn); // the roar is cut to 2 s
	m_enemyWasRoaring = roaring;
	m_main_camera->Update(dT_f); // must run after UpdateObjects so it orbits the player's position for THIS frame, not last frame's

	//check combat 
	std::vector<Collider*> allCollider = GetComponents<Collider>();

	if (allCollider.size() != 0)
	{
		for (int i = 0; i < allCollider.size() - 1; ++i)
		{
			for (int j = i + 1; j < allCollider.size(); ++j)
			{
				auto& colGroup1 = allCollider[i]->GetAllCollider();
				auto& colGroup2 = allCollider[j]->GetAllCollider();
				for (int x = 0; x < colGroup1.size(); ++x)
				{
					BaseCollider* col1 = colGroup1[x].get();
					for (int y = 0; y < colGroup2.size(); ++y)
					{
						BaseCollider* col2 = colGroup2[y].get();
						if (CollisionResolver::ResolveCollision(col1, col2))
						{
							col1->GetContactTracker().OnCollide(col2);
							col2->GetContactTracker().OnCollide(col1);
						}
					}
				}
			}
		}

		for (auto& collider : allCollider)
		{
			for (auto& subcollider : collider->GetAllCollider())
			{
				subcollider->GetContactTracker().UpdateCollideInfo();
			}
		}

		std::vector<HitResult> result{};
		for (auto& collider : allCollider)
		{
			if (!collider->IsHitNow()) continue;

			result.push_back(collider->ProcessHitInfo());
		}

		m_scenarioResolver.Resolve(result);
	}

	m_scenarioResolver.Update(dT_f);
	UpdateEmbers(gameDt); // R08
	m_particles.Update(gameDt);
	UpdateSlowClarity();
	{
		float hp = m_playerPtr->GetHpRatio();
		if (hp < m_lastPlayerHp) m_hurtFlashAge = 0;           // a hit landed on the player this tick
		else if (m_hurtFlashAge >= 0 && ++m_hurtFlashAge > m_hurtFlashFrames) m_hurtFlashAge = -1;
		m_lastPlayerHp = hp;
	}

	if (InputManager::Get().IsKeyPressed(VK_F1)) ImGuiLayer::Get().ToggleDebug();
	UpdateFlow(dT_f);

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
		UpdateIntro(deltaTime);
		break;
	case Flow::Playing:
		if (m_playerPtr->IsDead())
		{
			ChangeFlow(Flow::PlayerDown);
			m_enemyPtr->SetTarget(nullptr);
		}
		else if (m_enemyPtr->IsDead())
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
	m_playerPtr->transform->SetPosition(m_playerSpot.x - nx * m_playerEnterDistance, 0.0f, m_playerSpot.z - nz * m_playerEnterDistance);
	m_playerPtr->transform->SetRotation(0.0f, DirectX::XMConvertToDegrees(atan2f(nx, nz)), 0.0f);
	m_playerPtr->SetScripted(true);
	m_playerPtr->SetScriptedMove({ nx, 0.0f, nz });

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
		m_playerPtr, 1.1f, 0.0f);
}

void DemoScene::UpdateIntro(float deltaTime)
{
	m_introTime += deltaTime;
	DirectX::XMFLOAT3 p = m_playerPtr->transform->GetPosition();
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
			m_playerPtr->SetScriptedMove({ 0.0f, 0.0f, 0.0f });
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
		if (m_enemyPtr->IsTimelineFinished())
		{
			// back to the normal camera, behind the player facing the enemy; the fight starts
			m_main_camera->BlendFov(m_main_camera->BaseFov(), m_releaseSeconds);
			DirectX::XMFLOAT3 e = m_enemyPtr->transform->GetPosition();
			m_main_camera->EndCinematic(m_releaseSeconds, DirectX::XMConvertToDegrees(atan2f(e.x - p.x, e.z - p.z)));
			m_playerPtr->SetScripted(false);
			m_enemyPtr->SetTarget(m_playerPtr);
			SetIntroStep(IntroStep::Release);
		}
		break;
	case IntroStep::Release:
		if (m_introTime >= m_releaseSeconds) ChangeFlow(Flow::Playing);
		break;
	}
}

void DemoScene::Draw(uint64_t deltaTime)
{
	DirectX::XMMATRIX view = m_camera->GetViewMatrix();
	DirectX::XMMATRIX projection = m_camera->GetProjectionMatrix(m_width, m_height);
	DirectX::XMFLOAT3 camPos = m_main_camera->transform->GetPosition();

	float drain = std::clamp(GetPlayerDownProgress() / m_drainEnd, 0.0f, 1.0f);
	if (m_lookDev && m_lookDrain > 0.0f) drain = m_lookDrain;
	float slowSaturation = 1.0f + (m_slowSaturation - 1.0f) * m_slowClarity;
	m_renderer->SetSaturation((std::min)(1.0f - drain, slowSaturation)); // whichever takes more colour away
	DrawShadowPass(); // R02: before the camera's b0 upload (it uploads the sun's own view as b0)
	GpuProfiler::Get().Mark(m_context, "Clear + shadow map");

	// upload b0 once
	{
		// fill light: the main light's heading turned by m_fillYaw, tilted m_fillPitch down
		DirectX::XMFLOAT3 k = m_light->GetDirection();
		float yaw = atan2f(k.x, k.z) + DirectX::XMConvertToRadians(m_fillYaw);
		float pitch = DirectX::XMConvertToRadians(m_fillPitch);
		DirectX::XMFLOAT3 fillDir{ cosf(pitch) * sinf(yaw), -sinf(pitch), cosf(pitch) * cosf(yaw) };
		float h = m_hemiStrength, f = m_fillStrength;
		m_renderer->SetLightExtras({ m_skyColor.x * h, m_skyColor.y * h, m_skyColor.z * h, 1.0f },
			{ m_groundColor.x * h, m_groundColor.y * h, m_groundColor.z * h, 1.0f },
			fillDir, { m_fillColorRGB.x * f, m_fillColorRGB.y * f, m_fillColorRGB.z * f, 1.0f });
	}
	// R08: the post passes need the camera, the sun and the subject (depth of field focuses on the fighters)
	if (m_playerPtr && m_enemyPtr)
	{
		DirectX::XMFLOAT3 a = m_playerPtr->transform->GetPosition(), b = m_enemyPtr->transform->GetPosition();
		PostProcess::Get().SetFrameCamera(DirectX::XMMatrixTranspose(view) * DirectX::XMMatrixTranspose(projection), camPos,
			m_light->GetDirection(), m_camera->GetNearZ(), m_camera->GetFarZ(), { (a.x + b.x) * 0.5f, 1.2f, (a.z + b.z) * 0.5f });
	}
	m_renderer->SetMaterialGlobals({ 0.0f, 0.0f, 0.0f, m_envStrength },
		{ 0.0f, m_flipNormalGreen ? 1.0f : 0.0f, (float)m_materialView, 0.0f }); // R05
	if (m_fogOn) m_renderer->SetFog({ m_fogColor.x, m_fogColor.y, m_fogColor.z, m_fogDensity },
		{ m_fogSunColor.x, m_fogSunColor.y, m_fogSunColor.z, m_fogFalloff }, { m_fogStart, m_fogMaxOpacity, m_fogSunPower, 0.0f });
	m_renderer->UpdateFrame(m_context, view, projection, m_light->GetDirection(), m_light->GetColor(), m_light->GetAmbient(), camPos);

	if (m_skybox)
	{
		DirectX::XMMATRIX skyboxWorld = DirectX::XMMatrixScaling(500.0f, 500.0f, 500.0f) *
			DirectX::XMMatrixTranslation(camPos.x, camPos.y, camPos.z); // follows camera position only, never rotates
		m_renderer->UpdateObject(m_context, skyboxWorld);
		m_skybox->Draw(m_context);
	}

	if (m_skybox) m_skybox->GetCubemap().Bind(m_context, 4); // R05: t4/s4 the sky, for reflections
	for (std::unique_ptr<GameObject>& obj : m_objects)
	{
		// R02: the real shadow replaces the fake blob (unless kept on purpose)
		if (obj.get() == m_blobPtr && m_shadow.m_enabled && !m_blobWithShadows) continue;
		m_renderer->UpdateObject(m_context, obj->transform->GetWorldMatrix()); //upload b1 per object

		if (MeshRenderer* mesh = obj->GetComponent<MeshRenderer>())
		{
			mesh->Draw(m_context);
		}

		GameObject* o = obj.get();
		bool isPlayer = o == m_playerPtr;
		bool isEnemy = o == m_enemyPtr;
		bool drawBoxes = m_showHitboxes && ((isPlayer && m_showPlayerBoxes) || (isEnemy && m_showEnemyBoxes) || (!isPlayer && !isEnemy));

		if (drawBoxes)
		{
			if (BaseCollider* col = obj->GetComponent<BaseCollider>())
			{
				col->DrawDebug(m_HitboxDebugRenderer);
			}

			if (Collider* col = obj->GetComponent<Collider>())
			{
				for (auto& subcol : col->GetAllCollider())
				{
					subcol->DrawDebug(m_HitboxDebugRenderer);
				}
			}
		}
	}

	m_particles.Draw(m_context, camPos);
	m_HitboxDebugRenderer.Flush(m_context);
	GpuProfiler::Get().Mark(m_context, "Scene (sky, meshes, particles)");

	DrawHud();
	DrawDebugUI();
}

void DemoScene::UpdateLookDev()
{
	++m_lookTick;
	// slow-mo hold: what a counter's slow motion looks like, for as long as you want to study it
	static bool s_wasHolding = false;
	if (m_lookSlowHold) GameTime::SetTimeScale(m_lookSlowScale);
	else if (s_wasHolding) GameTime::SetTimeScale(1.0f);
	s_wasHolding = m_lookSlowHold;
	if (m_lookRepeat && m_lookRepeatTicks > 0 && m_lookTick % m_lookRepeatTicks == 0) FireLookHit(m_lookRepeatType);
	UpdateLookOrbit();
}

void DemoScene::UpdateLookOrbit()
{
	GameObject* target = m_lookOrbitTarget == 0 ? (GameObject*)m_playerPtr : (GameObject*)m_enemyPtr;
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
	if (m_playerPtr == nullptr || m_enemyPtr == nullptr) return;
	// through the real resolver: hit stop, push back, sparks, camera, slow motion, exactly as in the fight
	HitResult r{};
	switch (type)
	{
	case 0: r = { m_enemyPtr, m_playerPtr, HitType::Normal }; break;
	case 1: r = { m_playerPtr, m_enemyPtr, HitType::Normal }; break;
	case 2: r = { m_playerPtr, m_enemyPtr, HitType::Counter }; break;
	case 3: r = { m_enemyPtr, m_playerPtr, HitType::PerfectDodge }; break;
	default: r = { m_playerPtr, m_enemyPtr, HitType::Absorbed }; break;
	}
	m_scenarioResolver.Resolve({ r });
	if (type == 0) m_hurtFlashAge = 0; // the player's HP doesn't drop here, so start the F10 flash by hand
}

void DemoScene::ApplyLookPreset(int preset)
{
	PostProcess& pp = PostProcess::Get();
	m_sunColor = { 1.0f, 0.95f, 0.88f }; m_sunIntensity = 1.0f; // the older presets: the pre-R08 sun
	switch (preset)
	{
	case -1: // R08 gladiator dusk = the defaults: back-lit, golden haze, teal shadows, embers
		m_sunPitch = 26.0f; m_sunYaw = -135.0f; m_sunColor = { 1.0f, 0.82f, 0.6f }; m_sunIntensity = 1.6f;
		m_fogDensity = 0.016f; m_fogMaxOpacity = 0.8f; m_fogColor = { 0.55f, 0.42f, 0.30f }; m_fogSunColor = { 2.4f, 1.55f, 0.75f };
		pp.m_exposureEV = -0.2f; pp.m_temperature = 0.12f; pp.m_contrast = 1.35f; pp.m_saturation = 0.95f; break;
	case 0: // afternoon: the R01-R04 defaults
		m_sunPitch = 42.0f; m_sunYaw = 35.0f; m_fogDensity = 0.012f; m_fogMaxOpacity = 0.75f;
		m_fogColor = { 0.62f, 0.56f, 0.48f }; m_fogSunColor = { 1.30f, 1.05f, 0.75f };
		pp.m_exposureEV = 0.6f; pp.m_temperature = 0.08f; break;
	case 1: // golden hour: low sun, long shadows, orange haze
		m_sunPitch = 14.0f; m_sunYaw = 60.0f; m_fogDensity = 0.02f; m_fogMaxOpacity = 0.8f;
		m_fogColor = { 0.55f, 0.40f, 0.30f }; m_fogSunColor = { 1.8f, 1.0f, 0.45f };
		pp.m_exposureEV = 1.1f; pp.m_temperature = 0.22f; break;
	case 2: // high noon: short hard shadows, thin air
		m_sunPitch = 80.0f; m_sunYaw = 10.0f; m_fogDensity = 0.005f; m_fogMaxOpacity = 0.5f;
		m_fogColor = { 0.70f, 0.70f, 0.68f }; m_fogSunColor = { 1.1f, 1.05f, 0.95f };
		pp.m_exposureEV = 0.3f; pp.m_temperature = 0.02f; break;
	default: // dust storm: the far arena gone, the fight alone
		m_sunPitch = 35.0f; m_sunYaw = 35.0f; m_fogDensity = 0.045f; m_fogMaxOpacity = 0.92f;
		m_fogColor = { 0.60f, 0.48f, 0.36f }; m_fogSunColor = { 1.2f, 0.9f, 0.6f };
		pp.m_exposureEV = 0.8f; pp.m_temperature = 0.12f; break;
	}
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
	ImGui::TextDisabled("F5 pause, F6 one frame, F1 > Time for debug slow motion");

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
	if (ImGui::Button("Hurt flash")) m_hurtFlashAge = 0;
	ImGui::Checkbox("Hold slow motion", &m_lookSlowHold);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(120);
	ImGui::SliderFloat("scale", &m_lookSlowScale, 0.05f, 1.0f);
	ImGui::SliderFloat("Player-down drain preview", &m_lookDrain, 0.0f, 1.0f);

	ImGui::SeparatorText("Lighting presets (then fine-tune in Lighting)");
	const char* names[] = { "Gladiator dusk", "Afternoon", "Golden hour", "High noon", "Dust storm" };
	for (int i = 0; i < 5; ++i)
	{
		if (i > 0) ImGui::SameLine();
		if (ImGui::Button(names[i])) ApplyLookPreset(i - 1); // -1 = the R08 default look
	}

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
	PostProcess::Get().DrawRenderDebugUI();
	ImGui::End();
}

void DemoScene::DrawMaterialsUI()
{
	ImGui::Combo("Material view", &m_materialView,
		"Lit (normal)\0Normals\0Roughness (dark = glossy)\0Reflectance F0\0Diffuse only\0Sun highlight only\0Sky reflection only\0Rim only\0Shading model (grey default, orange skin, blue metal)\0");
	ImGui::SliderFloat("Sky reflections", &m_envStrength, 0.0f, 3.0f);
	ImGui::Checkbox("Flip normal map green", &m_flipNormalGreen);
	// R07: one entry per material slot (each its own shading model)
	auto slots = [](const char* who, MeshRenderer* mesh)
	{
		if (mesh == nullptr || !ImGui::TreeNode(who)) return;
		for (int s = 0; s < mesh->GetSlotCount(); ++s)
		{
			Material& m = mesh->GetSlotMaterial(s);
			ImGui::PushID(s);
			if (ImGui::TreeNode("slot", "slot %d: %s", s, m.slotName.c_str())) { m.DrawTuningUI(); ImGui::TreePop(); }
			ImGui::PopID();
		}
		ImGui::TreePop();
	};
	slots("Player", m_playerPtr ? m_playerPtr->GetLookMesh() : nullptr);
	slots("Enemy", m_enemyPtr ? m_enemyPtr->GetLookMesh() : nullptr);
	slots("Arena", m_arenaPtr ? m_arenaPtr->GetLookMesh() : nullptr);
}

void DemoScene::UpdateEmbers(float gameDt)
{
	// a steady trickle: N per second of GAME time (slow motion slows the trickle too), each one a tiny glowing
	// streak rising slowly with a little sideways drift. The particle system's own spark shader + HDR + bloom
	// make them glow; their own random generator keeps the fight's (replayed) randomness untouched.
	if (!m_embersOn || m_playerPtr == nullptr || m_enemyPtr == nullptr) return;
	m_emberDebt += m_embersPerSecond * gameDt;
	std::uniform_real_distribution<float> u(0.0f, 1.0f);
	DirectX::XMFLOAT3 a = m_playerPtr->transform->GetPosition(), b = m_enemyPtr->transform->GetPosition();
	while (m_emberDebt >= 1.0f)
	{
		m_emberDebt -= 1.0f;
		const float ang = u(m_emberRng) * 6.2831853f, r = sqrtf(u(m_emberRng)) * m_embersRadius;
		SparkBurst e;
		e.position = { (a.x + b.x) * 0.5f + cosf(ang) * r, 0.2f + u(m_emberRng) * 4.0f, (a.z + b.z) * 0.5f + sinf(ang) * r };
		e.direction = { u(m_emberRng) - 0.5f, 1.0f, u(m_emberRng) - 0.5f };
		e.count = 1;
		e.spread = 0.6f;
		e.speedMin = m_embersRise * 0.5f; e.speedMax = m_embersRise * 1.5f;
		e.lifeMin = 2.0f; e.lifeMax = 4.0f;
		e.length = 0.3f;
		e.width = 0.04f;
		e.color = { m_emberColor.x, m_emberColor.y, m_emberColor.z, 0.8f };
		e.drag = 0.1f;
		e.gravityScale = -0.02f; // hot: they rise, barely
		m_particles.Emit(e);
	}
}

void DemoScene::DrawShadowPass()
{
	// the sun from F1 pitch / yaw (the light object's own rotation is only its starting value)
	const float p = DirectX::XMConvertToRadians(m_sunPitch), y = DirectX::XMConvertToRadians(m_sunYaw);
	m_light->SetDirection({ cosf(p) * sinf(y), -sinf(p), cosf(p) * cosf(y) });
	m_light->SetColor({ m_sunColor.x * m_sunIntensity, m_sunColor.y * m_sunIntensity, m_sunColor.z * m_sunIntensity, 1.0f }); // R08

	if (m_shadow.m_enabled && m_playerPtr != nullptr && m_enemyPtr != nullptr)
	{
		// centre the map between the fighters: that's where the eye is, and where contact shadows matter
		DirectX::XMFLOAT3 a = m_playerPtr->transform->GetPosition(), b = m_enemyPtr->transform->GetPosition();
		m_shadow.Setup({ (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f }, m_light->GetDirection());

		// the same draw as the main pass, seen from the sun, depth only
		m_renderer->UpdateFrame(m_context, m_shadow.GetShaderView(), m_shadow.GetShaderProjection(),
			m_light->GetDirection(), m_light->GetColor(), m_light->GetAmbient(), {});
		m_shadow.Begin(m_context);
		MeshRenderer::s_depthOnly = true;
		for (std::unique_ptr<GameObject>& obj : m_objects)
		{
			if (MeshRenderer* mesh = obj->GetComponent<MeshRenderer>())
			{
				m_renderer->UpdateObject(m_context, obj->transform->GetWorldMatrix());
				mesh->Draw(m_context);
			}
		}
		MeshRenderer::s_depthOnly = false;
		m_shadow.End(m_context);
	}
	m_shadow.Bind(m_context); // t1/s1/b4 for the lit shaders (strength 0 when off)
}

void DemoScene::DrawHud()
{
	ImDrawList* dl = ImGui::GetForegroundDrawList();
	ImFont* font = ImGuiLayer::Get().GetHudFont() != nullptr ? ImGuiLayer::Get().GetHudFont() : ImGui::GetFont();
	const float W = (float)m_width;
	const float H = (float)m_height;
	DrawSlowVignette(dl); // first: under the HP bars

	auto centeredText = [&](const char* text, float size, float centerY, ImU32 color)
		{
			ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
			dl->AddText(font, size, ImVec2((W - ts.x) * 0.5f, centerY - ts.y * 0.5f), color, text);
		};
	auto bar = [&](float x, float y, float w, float h, float ratio, ImU32 fill)
		{
			dl->AddRectFilled(ImVec2(x - 2, y - 2), ImVec2(x + w + 2, y + h + 2), IM_COL32(10, 8, 12, 200)); // frame
			dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w * std::clamp(ratio, 0.0f, 1.0f), y + h), fill);
		};

	// HP bars (hidden on the black screens). TUNE: colors and layout.
	bool introReleased = m_flow == Flow::Intro && m_introStep == IntroStep::Release;
	if (m_flow == Flow::Playing || m_flow == Flow::Victory || m_flow == Flow::PlayerDown || introReleased)
	{
		bar(W * 0.2f, 40.0f, W * 0.6f, 14.0f, m_enemyPtr->GetHpRatio(), IM_COL32(170, 30, 40, 255));  // enemy: wide, top
		//bar(W * 0.2f, 60.0f, W * 0.6f, 5.0f, m_enemyPtr->GetStaggerRatio(), IM_COL32(235, 175, 50, 255)); // enemy stagger: full = Hurt
		bar(40.0f, H - 60.0f, W * 0.3f, 12.0f, m_playerPtr->GetHpRatio(), IM_COL32(150, 90, 220, 255)); // player: bottom-left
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
void DemoScene::ResolveBodyPush()
{
	if (m_playerPtr == nullptr || m_enemyPtr == nullptr) return;
	if (m_playerPtr->IsDead() || m_enemyPtr->IsDead()) return; // a body on the floor does not block

	DirectX::XMFLOAT3 p = m_playerPtr->transform->GetPosition();
	DirectX::XMFLOAT3 e = m_enemyPtr->transform->GetPosition();
	float dx = p.x - e.x; // enemy -> player
	float dz = p.z - e.z;
	float distance = sqrtf(dx * dx + dz * dz);
	float overlap = m_playerBodyRadius + m_enemyBodyRadius - distance;
	if (overlap <= 0.0f) return;

	// exactly on top of each other: no direction to push along, use the enemy's facing
	float nx = 0.0f, nz = 1.0f;
	if (distance > FLT_EPSILON) { nx = dx / distance; nz = dz / distance; }
	else
	{
		float yawRad = DirectX::XMConvertToRadians(m_enemyPtr->transform->GetRotation().y);
		nx = sinf(yawRad); nz = cosf(yawRad);
	}

	float playerPush = overlap * m_playerPushShare;
	float enemyPush = overlap - playerPush;
	p.x += nx * playerPush; p.z += nz * playerPush;
	e.x -= nx * enemyPush;  e.z -= nz * enemyPush;
	m_playerPtr->transform->SetPosition(p);
	m_enemyPtr->transform->SetPosition(e);
}

void DemoScene::DrawDebugUI()
{
	if (!ImGuiLayer::Get().IsDebugVisible()) return;

	// F1. Tuning while playing (V unlocks the mouse cursor so the sliders can be dragged).
	ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Tuning (F1)"))
	{
		m_scenarioResolver.DrawTuningUI();
	}
	if (ImGui::CollapsingHeader("Camera")) m_main_camera->DrawTuningUI();
	if (!m_lookDev && ImGui::Button("Open look-dev scene (F2)")) m_pendingScene = "LookDevScene";
	if (ImGui::CollapsingHeader("Render debug")) PostProcess::Get().DrawRenderDebugUI();
	if (ImGui::CollapsingHeader("Materials & rim (R05)")) DrawMaterialsUI();
	if (ImGui::CollapsingHeader("Lighting"))
	{
		ImGui::SeparatorText("Exposure & tone map (R01)");
		PostProcess::Get().DrawTuningUI();
		ImGui::SeparatorText("Lights");
		ImGui::SliderFloat("Sun pitch (down)", &m_sunPitch, 5.0f, 90.0f);
		ImGui::SliderFloat("Sun yaw", &m_sunYaw, -180.0f, 180.0f);
		ImGui::ColorEdit3("Sun colour", &m_sunColor.x, ImGuiColorEditFlags_Float);
		ImGui::SliderFloat("Sun intensity", &m_sunIntensity, 0.0f, 4.0f);
		ImGui::SeparatorText("Embers (R08)");
		ImGui::Checkbox("Embers", &m_embersOn);
		ImGui::SliderFloat("Embers per second", &m_embersPerSecond, 0.0f, 80.0f);
		ImGui::SliderFloat("Ember area radius (m)", &m_embersRadius, 2.0f, 40.0f);
		ImGui::SliderFloat("Ember rise (m/s)", &m_embersRise, 0.0f, 3.0f);
		ImGui::ColorEdit3("Ember colour", &m_emberColor.x, ImGuiColorEditFlags_Float);
		ImGui::SeparatorText("Shadow map (R02)");
		m_shadow.DrawTuningUI();
		if (ImGui::TreeNode("Shadow map texture (red = depth from the sun)"))
		{
			ImGui::Image((ImTextureID)(intptr_t)m_shadow.GetSrv(), ImVec2(256, 256));
			ImGui::TreePop();
		}
		ImGui::Checkbox("Keep blob shadow too", &m_blobWithShadows);
		ImGui::SeparatorText("Height fog (R04)");
		ImGui::Checkbox("Fog", &m_fogOn);
		ImGui::SliderFloat("Fog density", &m_fogDensity, 0.0f, 0.06f, "%.4f");
		ImGui::SliderFloat("Fog height falloff", &m_fogFalloff, 0.0f, 0.5f);
		ImGui::SliderFloat("Fog start (m)", &m_fogStart, 0.0f, 30.0f);
		ImGui::SliderFloat("Fog max opacity", &m_fogMaxOpacity, 0.0f, 1.0f);
		ImGui::ColorEdit3("Fog colour", &m_fogColor.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
		ImGui::ColorEdit3("Fog colour toward sun", &m_fogSunColor.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);
		ImGui::SliderFloat("Fog sun glow sharpness", &m_fogSunPower, 1.0f, 32.0f);
		ImGui::SliderFloat("Spark brightness (HDR)", &m_particles.emissive, 0.5f, 30.0f);
		ImGui::SeparatorText("Sky & fill");
		ImGui::SliderFloat("Hemisphere strength", &m_hemiStrength, 0.0f, 2.0f); // 0 = off (old look)
		ImGui::ColorEdit3("Sky colour (from above)", &m_skyColor.x);
		ImGui::ColorEdit3("Ground colour (from below)", &m_groundColor.x);
		ImGui::SliderFloat("Fill strength", &m_fillStrength, 0.0f, 1.5f);      // 0 = off
		ImGui::ColorEdit3("Fill colour", &m_fillColorRGB.x);
		ImGui::SliderFloat("Fill yaw (from main light)", &m_fillYaw, -180.0f, 180.0f);
		ImGui::SliderFloat("Fill pitch (down)", &m_fillPitch, -10.0f, 89.0f);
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
	if (ImGui::CollapsingHeader("Slow-mo clarity & hurt flash"))
	{
		ImGui::Text("now %.2f", m_slowClarity);
		ImGui::SliderInt("In (ticks)", &m_clarityInFrames, 1, 30);
		ImGui::SliderInt("Out (ticks)", &m_clarityOutFrames, 1, 60);
		ImGui::SliderFloat("Saturation at full slow-mo", &m_slowSaturation, 0.0f, 1.0f);
		ImGui::SliderFloat("Vignette strength", &m_vignetteStrength, 0.0f, 1.0f);
		ImGui::SliderFloat("Vignette width", &m_vignetteWidth, 0.05f, 0.5f);
		ImGui::ColorEdit3("Vignette colour", &m_vignetteColor.x);
		ImGui::SeparatorText("Hurt flash (player hit)");
		ImGui::SliderInt("Flash ticks", &m_hurtFlashFrames, 1, 60);
		ImGui::SliderFloat("Flash strength", &m_hurtFlashStrength, 0.0f, 1.0f);
		ImGui::ColorEdit3("Flash colour", &m_hurtFlashColor.x);
	}
	if (ImGui::CollapsingHeader("Body push"))
	{
		ImGui::SliderFloat("Player body radius", &m_playerBodyRadius, 0.1f, 2.0f);
		ImGui::SliderFloat("Enemy body radius", &m_enemyBodyRadius, 0.1f, 3.0f);
		ImGui::SliderFloat("Player share of the push", &m_playerPushShare, 0.0f, 1.0f); // 1 = the enemy never moves
	}
	if (ImGui::CollapsingHeader("Player") && m_playerPtr != nullptr) m_playerPtr->DrawTuningUI();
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

void DemoScene::UpdateSlowClarity()
{
	// how slowed the world is: 0 at normal speed, 1 at the resolver's slow-motion scale (hitstop is 1x: no layer)
	const float slowScale = m_scenarioResolver.GetSlowMotionScale();
	const float target = slowScale < 1.0f ? std::clamp((1.0f - GameTime::GetTimeScale()) / (1.0f - slowScale), 0.0f, 1.0f) : 0.0f;
	// fixed steps per tick (frames, not seconds), fast in / slow out
	const float step = 1.0f / (float)(std::max)(1, target > m_slowClarity ? m_clarityInFrames : m_clarityOutFrames);
	m_slowClarity = target > m_slowClarity ? (std::min)(target, m_slowClarity + step) : (std::max)(target, m_slowClarity - step);
}

void DemoScene::DrawSlowVignette(ImDrawList* dl) const
{
	if (m_slowClarity > 0.0f) DrawEdgeBands(dl, m_vignetteColor, m_vignetteStrength * m_slowClarity);
	if (m_hurtFlashAge >= 0)
	{
		// sharp peak, then ease out: the hit is the instant, the fade is the after-image
		float k = 1.0f - (float)m_hurtFlashAge / (float)(std::max)(1, m_hurtFlashFrames);
		DrawEdgeBands(dl, m_hurtFlashColor, m_hurtFlashStrength * k * k);
	}
}

void DemoScene::DrawEdgeBands(ImDrawList* dl, DirectX::XMFLOAT3 color, float alpha) const
{
	// four edge bands, opaque at the edge -> clear inward (corners get both: a rounded-looking falloff)
	const float W = (float)m_width, H = (float)m_height;
	const float bw = W * m_vignetteWidth, bh = H * m_vignetteWidth;
	const int a = (int)(255.0f * std::clamp(alpha, 0.0f, 1.0f));
	const ImU32 dark = IM_COL32((int)(color.x * 255), (int)(color.y * 255), (int)(color.z * 255), a);
	const ImU32 clear = IM_COL32((int)(color.x * 255), (int)(color.y * 255), (int)(color.z * 255), 0);
	dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(bw, H), dark, clear, clear, dark);          // left
	dl->AddRectFilledMultiColor(ImVec2(W - bw, 0), ImVec2(W, H), clear, dark, dark, clear);      // right
	dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(W, bh), dark, dark, clear, clear);          // top
	dl->AddRectFilledMultiColor(ImVec2(0, H - bh), ImVec2(W, H), clear, clear, dark, dark);      // bottom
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
	m_directional_light.reset();
	m_skybox.reset();
	m_light = nullptr;
	m_camera = nullptr;
	m_playerPtr = nullptr;
	m_enemyPtr = nullptr;
	m_arenaPtr = nullptr;
	m_scenarioResolver.SetCamera(nullptr);
	m_scenarioResolver.SetParticle(nullptr);
	m_particles.Clear();
	m_scenarioResolver.Reset();
	m_renderer->SetSaturation(1.0f);
}