#include "TitleScene.h"
#include "../../Engine/Core/Renderer.h"
#include "../../Engine/Core/InputManager.h"
#include "../../Engine/Core/SceneManager.h"
#include "../../Engine/Core/ImGuiLayer.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../Actor/Body/ActorBody.h"
#include <algorithm>
#include <cmath>

void TitleScene::Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height)
{
	m_renderer = renderer;
	m_context = context;
	m_device = device;
	m_width = width;
	m_height = height;
	m_time = 0.0f;
	m_fadeTime = -1.0f;

	m_main_camera = std::make_unique<MainCamera>();
	m_main_camera->Init(device);
	m_camera = m_main_camera->GetComponent<CameraComponent>();

	// the same body as the player actor in the fight, on display: no actor, no states, it stands in its stand clip
	std::unique_ptr<ActorBody> fighter = std::make_unique<ActorBody>();
	std::vector<std::string> problems;
	if (!fighter->Load(kFighterFile, problems))
	{
		std::wstring msg = L"TitleScene: the fighter's body is refused (" + std::to_wstring(problems.size()) + L" problems):\n";
		for (const std::string& p : problems) msg += L"  - " + Debug::ToWideString(p.c_str()) + L"\n";
		Debug::Log(msg);
	}
	fighter->Init(m_device);
	m_fighter = fighter.get();
	m_objects.push_back(std::move(fighter));
	m_fighter->transform->SetPosition(2.5f, -12.0f, 0.0f);
	m_fighter->transform->SetScale(0.08f, 0.08f, 0.08f);
	m_fighter->transform->SetRotation(0.0f, m_fighterYaw, 0.0f);
}

void TitleScene::Update(uint64_t deltaTime)
{
	float dT_f = deltaTime / 1000000.0f;
	m_time += dT_f;
	UpdateObjects(dT_f);

	// fixed camera with a slow drift (the camera's state machine has no targets here, so it leaves the transform alone)
	m_main_camera->Update(dT_f);
	float sway = sinf(m_time * 0.4f) * m_swayAmount;
	m_main_camera->transform->SetPosition(m_eye.x + sway, m_eye.y + sway * 0.3f, m_eye.z);
	m_camera->SetLookAt(m_look);

	InputManager& input = InputManager::Get();
	bool start = input.IsKeyPressed(VK_SPACE) || input.GetPad().IsPressed(PadButton::Cross) || input.GetPad().IsPressed(PadButton::Options);
	if (m_fadeTime < 0.0f && start) m_fadeTime = 0.0f;
	if (m_fadeTime >= 0.0f)
	{
		m_fadeTime += dT_f;
		if (m_fadeTime >= m_fadeSeconds) SceneManager::GetInstance().SetScene("DemoScene");
	}
}

void TitleScene::Draw(uint64_t deltaTime)
{
	// R09: the same pipeline as the fight, with its own look (title.look.json: one hard key light from behind his
	// front / above, little ambient, no fog, no shadows, no sky): he stands out of the black
	FrameView view;
	view.view = m_camera->GetShaderViewMatrix();
	view.projection = m_camera->GetProjectionMatrix(m_width, m_height);
	view.cameraPos = m_main_camera->transform->GetPosition();
	view.nearZ = m_camera->GetNearZ();
	view.farZ = m_camera->GetFarZ();
	view.look = &m_renderer->Look("title");
	m_renderer->BeginView(view, {});
	for (std::unique_ptr<GameObject>& obj : m_objects) m_renderer->DrawObject(obj.get());
	m_renderer->EndView();
	DrawTitleText();
}

void TitleScene::DrawTitleText()
{
	ImDrawList* dl = ImGui::GetForegroundDrawList();
	ImFont* font = ImGuiLayer::Get().GetHudFont() != nullptr ? ImGuiLayer::Get().GetHudFont() : ImGui::GetFont();
	const float W = (float)m_width;
	const float H = (float)m_height;

	// title, right side, stacked
	const char* line1 = "Inferno";
	const char* line2 = "Rage";
	float x = W * 0.58f;
	dl->AddText(font, 38.0f, ImVec2(x + 4.0f, H * 0.30f), IM_COL32(200, 40, 40, 255), line1);
	dl->AddText(font, 120.0f, ImVec2(x, H * 0.30f + 36.0f), IM_COL32(245, 240, 235, 255), line2);
	dl->AddRectFilled(ImVec2(x + 4.0f, H * 0.30f + 168.0f), ImVec2(x + 260.0f, H * 0.30f + 172.0f), IM_COL32(200, 40, 40, 255));

	// PRESS SPACE TO PLAY: bottom centre, slow pulse (fast once pressed)
	const char* prompt = "PRESS SPACE TO PLAY";
	float pulse = m_fadeTime >= 0.0f ? (fmodf(m_time * 12.0f, 2.0f) < 1.0f ? 1.0f : 0.2f)
		: 0.45f + 0.55f * (0.5f + 0.5f * sinf(m_time * 3.0f));
	ImVec2 ts = font->CalcTextSizeA(30.0f, FLT_MAX, 0.0f, prompt);
	dl->AddText(font, 30.0f, ImVec2(x + 4.0f, H * 0.30f + 200.0f), IM_COL32(235, 230, 225, (int)(255 * pulse)), prompt);

	if (m_fadeTime >= 0.0f)
	{
		float a = std::clamp(m_fadeTime / m_fadeSeconds, 0.0f, 1.0f);
		dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(0, 0, 0, (int)(255 * a)));
	}
}

void TitleScene::Dispose()
{
	m_objects.clear();
	m_fighter = nullptr;
	m_main_camera.reset();
	m_camera = nullptr;
}
