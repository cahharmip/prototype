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
	// which lines of m_refused fit the panel and where; made again only when the window size changes
	void FitRefusedPanel(ImFont* font, float x, float top);
	void DrawRefusedFiles(ImDrawList* dl, ImFont* font, float x, float top);

	std::unique_ptr<MainCamera> m_main_camera = nullptr;
	CameraComponent* m_camera = nullptr; //cache camera
	ActorBody* m_fighter = nullptr;       // owned by m_objects
	static constexpr const char* kFighterFile = "Game/Assets/Actors/player.actor.json"; // its body section
	float m_time = 0.0f;
	float m_fadeTime = -1.0f;             // < 0 = not leaving yet
	std::vector<RefusedActorFile> m_refused; // the fight's own verdict, read when the title opens
	struct PanelLine { std::string text; bool heading = false; float y = 0.0f; }; // y: from the panel's text top
	std::vector<PanelLine> m_refusedLines;  // what FitRefusedPanel chose
	float m_refusedWrap = 0.0f;             // px, the text column's width
	float m_refusedHeight = 0.0f;           // px, the panel's height
	UINT m_refusedFitWidth = 0, m_refusedFitHeight = 0; // the window size the fit is for (0 = not fitted)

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
	float m_refusedLineGap = 4.5f;        // px between lines
	float m_refusedAccentWidth = 4.0f;    // px, the red edge on the panel's left
	DirectX::XMFLOAT4 m_refusedHeadingColor{ 235 / 255.0f, 90 / 255.0f, 80 / 255.0f, 1.0f };  // the title's red, lifted to read on the panel
	DirectX::XMFLOAT4 m_refusedLineColor{ 235 / 255.0f, 230 / 255.0f, 225 / 255.0f, 1.0f };    // the prompt's off-white
	DirectX::XMFLOAT4 m_refusedPanelColor{ 10 / 255.0f, 8 / 255.0f, 12 / 255.0f, 210 / 255.0f };
	DirectX::XMFLOAT4 m_refusedAccentColor{ 200 / 255.0f, 40 / 255.0f, 40 / 255.0f, 1.0f };    // the title's red
};
