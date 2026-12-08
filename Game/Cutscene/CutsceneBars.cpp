#include "CutsceneBars.h"
#include "CutsceneStage.h"
#include "../../Engine/Core/VfxLibrary.h"
#include "../Camera/MainCamera.h"
#include "../Data/DataReader.h"
#include "../Actor/Body/ActorBody.h"
#include "../Scene/BodyAura.h"
#include "../Scene/StatusResolver.h"
#include <cmath>
#include <functional>
#include <utility>

namespace
{
	bool IsOneOf(const std::string& value, std::initializer_list<const char*> names)
	{
		for (const char* name : names) if (value == name) return true;
		return false;
	}

	bool ReadName(DataReader& bar, const char* key, std::string& value, std::initializer_list<const char*> names)
	{
		bar.Text(key, value);
		if (IsOneOf(value, names)) return true;
		std::string list;
		for (const char* name : names) list += (list.empty() ? "" : ", ") + std::string(name);
		bar.GetProblems().Warn(bar.GetWhere() + "." + key + " = \"" + value + "\" is not one of " + list + ": the bar is left out");
		return false;
	}

	DirectX::XMFLOAT3 Along(const DirectX::XMFLOAT3& anchor, DirectX::XMFLOAT2 direction, float forward, float right, float height)
	{
		return { anchor.x + direction.x * forward + direction.y * right, height, anchor.z + direction.y * forward - direction.x * right };
	}

	class PlaceBar : public ICutsceneBar
	{
	public:
		bool Read(DataReader& bar) override
		{
			bar.Number("forward", m_forward, -30.0f, 30.0f);
			bar.Number("height", m_height, -5.0f, 60.0f);
			return ReadName(bar, "actor", m_actor, { "player", "enemy" }) & ReadName(bar, "spawnPoint", m_spawnPoint, { "playerSpawnPoint", "enemySpawnPoint" })
				& ReadName(bar, "face", m_face, { "playerSpawnPoint", "enemySpawnPoint" });
		}
		void Start(CutsceneStage& stage) override { Apply(stage); }
		void Settle(CutsceneStage& stage) override { Apply(stage); }
	private:
		void Apply(CutsceneStage& stage) const
		{
			GameObject* actor = stage.Actor(m_actor);
			if (actor == nullptr) return;
			const DirectX::XMFLOAT2 direction = stage.SpawnDirection();
			const DirectX::XMFLOAT3& spawnPoint = *stage.SpawnPoint(m_spawnPoint);
			actor->transform->SetPosition(spawnPoint.x + direction.x * m_forward, m_height, spawnPoint.z + direction.y * m_forward);
			const float faceX = m_face == "enemySpawnPoint" ? direction.x : -direction.x;
			const float faceZ = m_face == "enemySpawnPoint" ? direction.y : -direction.y;
			actor->transform->SetRotation(0.0f, DirectX::XMConvertToDegrees(atan2f(faceX, faceZ)), 0.0f);
		}
		std::string m_actor, m_spawnPoint, m_face;
		float m_forward = 0.0f, m_height = 0.0f;
	};

	class CameraShotBar : public ICutsceneBar
	{
	public:
		bool Read(DataReader& bar) override
		{
			bar.Number("forward", m_forward, -30.0f, 30.0f);
			bar.Number("right", m_right, -30.0f, 30.0f);
			bar.Number("height", m_height, -5.0f, 60.0f);
			bar.Number("lookHeight", m_lookHeight, 0.0f, 10.0f);
			bar.Number("blendSeconds", m_blendSeconds, 0.0f, 5.0f);
			return ReadName(bar, "anchor", m_anchor, { "playerSpawnPoint", "enemySpawnPoint", "player", "enemy" }) & ReadName(bar, "look", m_look, { "player", "enemy" });
		}
		void Start(CutsceneStage& stage) override
		{
			if (stage.camera == nullptr) return;
			const DirectX::XMFLOAT3* spawnPoint = stage.SpawnPoint(m_anchor);
			const GameObject* actor = stage.Actor(m_anchor);
			if (spawnPoint == nullptr && actor == nullptr) return;
			const DirectX::XMFLOAT3 anchor = spawnPoint != nullptr ? *spawnPoint : actor->transform->GetPosition();
			stage.camera->BeginCinematic();
			stage.camera->SetCinematicShot(Along(anchor, stage.SpawnDirection(), m_forward, m_right, m_height), stage.Actor(m_look), m_lookHeight, m_blendSeconds);
		}
	private:
		std::string m_anchor, m_look;
		float m_forward = 0.0f, m_right = 0.0f, m_height = 1.0f, m_lookHeight = 1.0f, m_blendSeconds = 0.0f;
	};

	class CameraReleaseBar : public ICutsceneBar
	{
	public:
		bool Read(DataReader& bar) override { (void)bar; return true; }
		void Start(CutsceneStage& stage) override
		{
			if (stage.camera == nullptr || stage.player == nullptr || stage.enemy == nullptr) return;
			const DirectX::XMFLOAT3 player = stage.player->transform->GetPosition();
			const DirectX::XMFLOAT3 enemy = stage.enemy->transform->GetPosition();
			stage.camera->BlendFov(stage.camera->GetBaseFov(), stage.releaseSeconds);
			stage.camera->EndCinematic(stage.releaseSeconds, DirectX::XMConvertToDegrees(atan2f(enemy.x - player.x, enemy.z - player.z)));
		}
	};

	class FovBar : public ICutsceneBar
	{
	public:
		bool Read(DataReader& bar) override
		{
			bar.Number("degrees", m_degrees, 10.0f, 120.0f);
			bar.Number("seconds", m_seconds, 0.0f, 5.0f);
			return true;
		}
		void Start(CutsceneStage& stage) override { if (stage.camera != nullptr) stage.camera->BlendFov(m_degrees, m_seconds); }
	private:
		float m_degrees = 70.0f, m_seconds = 0.5f;
	};

	class ShakeBar : public ICutsceneBar
	{
	public:
		bool Read(DataReader& bar) override
		{
			bar.Number("seconds", m_seconds, 0.0f, 10.0f);
			bar.Number("amplitude", m_amplitude, 0.0f, 3.0f);
			bar.Number("sustain", m_sustain, 0.0f, 1.0f);
			bar.Number("rampIn", m_rampIn, 0.0f, 5.0f);
			return true;
		}
		void Start(CutsceneStage& stage) override { if (stage.camera != nullptr) stage.camera->Shake(m_seconds, m_amplitude, m_sustain, m_rampIn); }
	private:
		float m_seconds = 0.5f, m_amplitude = 0.1f, m_sustain = 0.0f, m_rampIn = 0.0f;
	};

	class AuraBar : public ICutsceneBar
	{
	public:
		bool Read(DataReader& bar) override
		{
			bar.Text("profile", m_profile);
			bar.Whole("level", m_level, 0, 10);
			if (m_profile.empty()) { bar.GetProblems().Warn(bar.GetWhere() + ": no \"profile\" (an aura in aura.json): the bar is left out"); return false; }
			return ReadName(bar, "actor", m_actor, { "player", "enemy" });
		}
		void Start(CutsceneStage& stage) override { if (stage.aura != nullptr) stage.aura->Show(m_profile, stage.Actor(m_actor), m_level); }
	private:
		std::string m_actor, m_profile;
		int m_level = 1;
	};

	class VfxBar : public ICutsceneBar
	{
	public:
		bool Read(DataReader& bar) override
		{
			bar.Text("effect", m_effect);
			bar.Number("offsetY", m_offsetY, -2.0f, 8.0f);
			bar.Number("scale", m_scale, 0.1f, 10.0f);
			if (m_effect.empty()) { bar.GetProblems().Warn(bar.GetWhere() + ": no \"effect\" (a file in Game/Assets/Vfx/): the bar is left out"); return false; }
			return ReadName(bar, "actor", m_actor, { "player", "enemy" });
		}
		void Start(CutsceneStage& stage) override
		{
			const GameObject* actor = stage.Actor(m_actor);
			if (stage.vfx != nullptr && actor != nullptr) stage.vfx->Play(m_effect, VfxLibrary::AtFeet(*actor, m_offsetY, m_scale));
		}
	private:
		std::string m_actor, m_effect;
		float m_offsetY = 0.0f, m_scale = 1.0f;
	};

	class ActorClipBar : public ICutsceneBar
	{
	public:
		bool Read(DataReader& bar) override
		{
			bar.Text("timeline", m_timeline);
			bar.Flag("letGo", m_letGo);
			if (m_timeline.empty()) { bar.GetProblems().Warn(bar.GetWhere() + ": no \"timeline\" (one of the actor's timelines): the bar is left out"); return false; }
			return ReadName(bar, "actor", m_actor, { "enemy" });
		}
		void Start(CutsceneStage& stage) override { if (stage.enemy != nullptr) stage.enemy->PlayCutsceneTimeline(m_timeline, m_letGo); }
	private:
		std::string m_actor, m_timeline;
		bool m_letGo = false;
	};

	class FallBar : public ICutsceneBar
	{
	public:
		bool Read(DataReader& bar) override
		{
			bar.Number("gravity", m_gravity, 1.0f, 200.0f);
			bar.Number("landShakeSeconds", m_landShakeSeconds, 0.0f, 5.0f);
			bar.Number("landShakeAmplitude", m_landShakeAmplitude, 0.0f, 3.0f);
			bar.Flag("landDust", m_landDust);
			return ReadName(bar, "actor", m_actor, { "enemy" });
		}
		void Start(CutsceneStage& stage) override { (void)stage; m_speed = 0.0f; }
		bool Update(CutsceneStage& stage, float deltaTime) override
		{
			if (stage.enemy == nullptr) return true;
			m_speed += m_gravity * deltaTime;
			DirectX::XMFLOAT3 position = stage.enemy->transform->GetPosition();
			position.y -= m_speed * deltaTime;
			const bool isLanded = position.y <= 0.0f;
			if (isLanded)
			{
				position.y = 0.0f;
				if (stage.camera != nullptr) stage.camera->Shake(m_landShakeSeconds, m_landShakeAmplitude);
				if (m_landDust) stage.enemy->EmitLandingDust();
			}
			stage.enemy->transform->SetPosition(position);
			return isLanded;
		}
	private:
		std::string m_actor;
		float m_gravity = 45.0f, m_landShakeSeconds = 0.5f, m_landShakeAmplitude = 0.3f, m_speed = 0.0f;
		bool m_landDust = true;
	};

	class DustBar : public ICutsceneBar
	{
	public:
		bool Read(DataReader& bar) override { return ReadName(bar, "actor", m_actor, { "enemy" }); }
		void Start(CutsceneStage& stage) override { if (stage.enemy != nullptr) stage.enemy->EmitLandingDust(); }
	private:
		std::string m_actor;
	};

	class TargetBar : public ICutsceneBar
	{
	public:
		bool Read(DataReader& bar) override
		{
			return ReadName(bar, "actor", m_actor, { "enemy" }) & ReadName(bar, "target", m_target, { "player", "none" });
		}
		void Start(CutsceneStage& stage) override
		{
			if (stage.enemy != nullptr && stage.enemy->GetActor() != nullptr) stage.enemy->GetActor()->SetTarget(m_target == "player" ? stage.player : nullptr);
		}
	private:
		std::string m_actor, m_target;
	};

	class NextPhaseBar : public ICutsceneBar
	{
	public:
		bool Read(DataReader& bar) override { return ReadName(bar, "actor", m_actor, { "enemy" }); }
		void Start(CutsceneStage& stage) override
		{
			if (stage.enemy == nullptr) return;
			if (stage.status != nullptr) stage.status->RefillHp(stage.enemy);
			stage.enemy->StartNextPhase();
		}
	private:
		std::string m_actor;
	};

	class PlayerControlBar : public ICutsceneBar
	{
	public:
		bool Read(DataReader& bar) override
		{
			if (!ReadName(bar, "control", m_control, { "script", "player" })) return false;
			return m_control == "player" || ReadName(bar, "move", m_move, { "towardEnemySpawnPoint", "stand" });
		}
		void Start(CutsceneStage& stage) override
		{
			if (!stage.playerScript) return;
			if (m_control == "player") { stage.playerScript(false, { 0.0f, 0.0f, 0.0f }); return; }
			const DirectX::XMFLOAT2 direction = stage.SpawnDirection();
			stage.playerScript(true, m_move == "towardEnemySpawnPoint" ? DirectX::XMFLOAT3{ direction.x, 0.0f, direction.y } : DirectX::XMFLOAT3{ 0.0f, 0.0f, 0.0f });
		}
	private:
		std::string m_control, m_move;
	};

	template <class Bar> std::unique_ptr<ICutsceneBar> MakeBar() { return std::make_unique<Bar>(); }

	const std::pair<const char*, std::unique_ptr<ICutsceneBar>(*)()> kKinds[] = {
		{ "place", MakeBar<PlaceBar> },
		{ "cameraShot", MakeBar<CameraShotBar> },
		{ "cameraRelease", MakeBar<CameraReleaseBar> },
		{ "fov", MakeBar<FovBar> },
		{ "shake", MakeBar<ShakeBar> },
		{ "aura", MakeBar<AuraBar> },
		{ "vfx", MakeBar<VfxBar> },
		{ "actorClip", MakeBar<ActorClipBar> },
		{ "fall", MakeBar<FallBar> },
		{ "dust", MakeBar<DustBar> },
		{ "target", MakeBar<TargetBar> },
		{ "nextPhase", MakeBar<NextPhaseBar> },
		{ "playerControl", MakeBar<PlayerControlBar> },
	};
}

std::unique_ptr<ICutsceneBar> CutsceneBars::Make(const std::string& type)
{
	for (const auto& [name, make] : kKinds) if (type == name) return make();
	return nullptr;
}

std::vector<std::string> CutsceneBars::GetTypes()
{
	std::vector<std::string> types;
	for (const auto& [name, make] : kKinds) types.push_back(name);
	return types;
}

GameObject* CutsceneStage::Actor(const std::string& name) const
{
	if (name == "player") return player;
	if (name == "enemy") return enemy;
	return nullptr;
}

const DirectX::XMFLOAT3* CutsceneStage::SpawnPoint(const std::string& name) const
{
	if (name == "playerSpawnPoint") return &playerSpawnPoint;
	if (name == "enemySpawnPoint") return &enemySpawnPoint;
	return nullptr;
}
