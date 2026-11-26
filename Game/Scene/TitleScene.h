#pragma once
#include "../../Engine/Core/BaseScene.h"
#include "../Camera/MainCamera.h"

class ActorBody;

// Title: black, the fighter standing in his idle, seen side-on, left of centre; PRESS SPACE TO PLAY.
// Space fades to black and starts the fight (DemoScene, which opens with its intro).
class TitleScene : public BaseScene {
public:
	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height) override;
	void Update(uint64_t deltaTime) override;
	void Draw(uint64_t deltaTime) override;
	void Dispose() override;
private:
	void DrawTitleText();

	std::unique_ptr<MainCamera> m_main_camera = nullptr;
	CameraComponent* m_camera = nullptr; //cache camera
	ActorBody* m_fighter = nullptr;       // owned by m_objects
	static constexpr const char* kFighterFile = "Game/Assets/Actors/player.actor.json"; // its body section
	float m_time = 0.0f;
	float m_fadeTime = -1.0f;             // < 0 = not leaving yet

	// TUNE
	float m_fighterYaw = 90.0f;           // faces +X = screen right: his side to the camera
	DirectX::XMFLOAT3 m_eye{ 1.1f, 1.25f, -3.6f };
	DirectX::XMFLOAT3 m_look{ 1.1f, 1.05f, 0.0f }; // looking right of him puts him left of centre
	float m_swayAmount = 0.06f;           // a slow camera drift so the still frame breathes
	float m_fadeSeconds = 0.5f;
};
