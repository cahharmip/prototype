#pragma once
#include "../../Engine/Core/BaseScene.h"
#include "../Camera/MainCamera.h"
#include "../Actor/Runtime/ActorFile.h"

class ActorBody;
struct ImDrawList;
struct ImFont;

// Title: black, the fighter standing in his idle, seen side-on, left of centre; PRESS SPACE TO PLAY.
// Space fades to black and starts the fight (DemoScene, which opens with its intro).
// An actor file the fight would refuse is listed under the prompt with its problems, the same lines the log prints,
// so a broken file is seen where the game starts; the fight still starts, without that actor.
class TitleScene : public BaseScene {
public:
	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height) override;
	void Update(uint64_t deltaTime) override;
	void Draw(uint64_t deltaTime) override;
	void Dispose() override;
private:
	void DrawTitleText();
	void DrawRefusedFiles(ImDrawList* dl, ImFont* font, float x, float top);

	std::unique_ptr<MainCamera> m_main_camera = nullptr;
	CameraComponent* m_camera = nullptr; //cache camera
	ActorBody* m_fighter = nullptr;       // owned by m_objects
	static constexpr const char* kFighterFile = "Game/Assets/Actors/player.actor.json"; // its body section
	float m_time = 0.0f;
	float m_fadeTime = -1.0f;             // < 0 = not leaving yet
	std::vector<RefusedActorFile> m_refused; // the fight's own verdict, read when the title opens

	// TUNE
	float m_fighterYaw = 90.0f;           // faces +X = screen right: his side to the camera
	DirectX::XMFLOAT3 m_eye{ 1.1f, 1.25f, -3.6f };
	DirectX::XMFLOAT3 m_look{ 1.1f, 1.05f, 0.0f }; // looking right of him puts him left of centre
	float m_swayAmount = 0.06f;           // a slow camera drift so the still frame breathes
	float m_fadeSeconds = 0.5f;
	// the refused-files panel: under the prompt, in the title's column, down to the window's edge
	float m_refusedGap = 56.0f;           // px from the prompt's top to the panel's top
	float m_refusedTextSize = 18.0f;      // px
	float m_refusedPad = 12.0f;           // px inside the panel
	float m_refusedEdge = 24.0f;          // px kept free at the window's right and bottom edges
};
