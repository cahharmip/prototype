#pragma once
#include "../../Engine/Core/BaseScene.h"
#include "../Camera/MainCamera.h"
#include "../Actor/Runtime/ActorFile.h"

class ActorBody;
struct ImDrawList;
struct ImFont;

class TitleScene : public BaseScene {
public:
	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height) override;
	void Update(uint64_t deltaTime) override;
	void Draw(uint64_t deltaTime) override;
	void Dispose() override;
private:
	void DrawTitleText();
	void FitRefusedPanel(ImFont* font, float x, float top);
	void DrawRefusedFiles(ImDrawList* dl, ImFont* font, float x, float top);

	std::unique_ptr<MainCamera> m_main_camera = nullptr;
	CameraComponent* m_camera = nullptr;
	ActorBody* m_fighter = nullptr;
	static constexpr const char* kFighterFile = "Game/Assets/Actors/player.actor.json";
	float m_time = 0.0f;
	float m_fadeTime = -1.0f;
	std::vector<RefusedActorFile> m_refused;
	struct PanelLine { std::string text; bool heading = false; float y = 0.0f; };
	std::vector<PanelLine> m_refusedLines;
	float m_refusedWrap = 0.0f;
	float m_refusedHeight = 0.0f;
	UINT m_refusedFitWidth = 0, m_refusedFitHeight = 0;

	float m_fighterYaw = 90.0f;
	DirectX::XMFLOAT3 m_eye{ 1.1f, 1.25f, -3.6f };
	DirectX::XMFLOAT3 m_look{ 1.1f, 1.05f, 0.0f };
	float m_swayAmount = 0.06f;
	float m_fadeSeconds = 0.5f;
	float m_refusedGap = 56.0f;
	float m_refusedTextSize = 18.0f;
	float m_refusedPad = 12.0f;
	float m_refusedEdge = 24.0f;
	float m_refusedLineGap = 4.5f;
	float m_refusedAccentWidth = 4.0f;
	DirectX::XMFLOAT4 m_refusedHeadingColor{ 235 / 255.0f, 90 / 255.0f, 80 / 255.0f, 1.0f };
	DirectX::XMFLOAT4 m_refusedLineColor{ 235 / 255.0f, 230 / 255.0f, 225 / 255.0f, 1.0f };
	DirectX::XMFLOAT4 m_refusedPanelColor{ 10 / 255.0f, 8 / 255.0f, 12 / 255.0f, 210 / 255.0f };
	DirectX::XMFLOAT4 m_refusedAccentColor{ 200 / 255.0f, 40 / 255.0f, 40 / 255.0f, 1.0f };
};
