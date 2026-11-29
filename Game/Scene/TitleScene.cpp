#include "TitleScene.h"
#include "../../Engine/Core/Renderer.h"
#include "../../Engine/Core/InputManager.h"
#include "../../Engine/Core/SceneManager.h"
#include "../../Engine/Core/ImGuiLayer.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../Actor/Body/ActorBody.h"
#include "FightCast.h"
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

	// each open: a file fixed while the game ran shows as fixed when the title comes back
	m_refused = FightCast::RefusedFiles(m_device);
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

	DrawRefusedFiles(dl, font, x + 4.0f, H * 0.30f + 200.0f + m_refusedGap);

	if (m_fadeTime >= 0.0f)
	{
		float a = std::clamp(m_fadeTime / m_fadeSeconds, 0.0f, 1.0f);
		dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(0, 0, 0, (int)(255 * a)));
	}
}

void TitleScene::DrawRefusedFiles(ImDrawList* dl, ImFont* font, float x, float top)
{
	if (m_refused.empty()) return;
	const ImU32 headingColor = IM_COL32(235, 90, 80, 255); // the title's red, lifted to read on the dark panel
	const ImU32 lineColor = IM_COL32(235, 230, 225, 255);

	// wrapped to the column, down to the window's edge. Which files are refused matters most, so every file's heading
	// gets its place first; the problem lines fill what is left, in file order, and a file whose lines do not all fit
	// says how many are left out. Never cut mid-line.
	const float wrap = (float)m_width - m_refusedEdge - x - 2.0f * m_refusedPad;
	const float room = (float)m_height - m_refusedEdge - m_refusedPad - (top + m_refusedPad);
	const float lineGap = m_refusedTextSize * 0.25f;
	auto heightOf = [&](const std::string& text) { return font->CalcTextSizeA(m_refusedTextSize, FLT_MAX, wrap, text.c_str()).y + lineGap; };
	auto moreLine = [](size_t n, const char* what) { return "... " + std::to_string(n) + " more " + what + (n == 1 ? "" : "s") + " (the log has every one)"; };
	const float moreHeight = heightOf("x");

	size_t files = 0;
	float used = 0.0f;
	for (; files < m_refused.size(); ++files)
	{
		const bool last = files + 1 == m_refused.size();
		const float h = heightOf(m_refused[files].Heading()) + (m_refused[files].problems.empty() ? 0.0f : moreHeight);
		if (used + h + (last ? 0.0f : moreHeight) > room) break;
		used += h;
	}
	std::vector<size_t> shown(files, 0); // problem lines shown per file
	for (size_t f = 0; f < files; ++f)
	{
		const std::vector<std::string>& problems = m_refused[f].problems;
		for (; shown[f] < problems.size(); ++shown[f])
		{
			// a file's last line frees the place its "more" line kept
			const float h = heightOf("- " + problems[shown[f]]) - (shown[f] + 1 == problems.size() ? moreHeight : 0.0f);
			if (used + h > room) break;
			used += h;
		}
		if (shown[f] < problems.size()) break; // the rest stay in file order behind it
	}

	struct Line { std::string text; ImU32 color; };
	std::vector<Line> lines;
	for (size_t f = 0; f < files; ++f)
	{
		const RefusedActorFile& file = m_refused[f];
		lines.push_back({ file.Heading(), headingColor });
		for (size_t i = 0; i < shown[f]; ++i) lines.push_back({ "- " + file.problems[i], lineColor });
		if (shown[f] < file.problems.size()) lines.push_back({ moreLine(file.problems.size() - shown[f], "line"), lineColor });
	}
	if (files < m_refused.size()) lines.push_back({ moreLine(m_refused.size() - files, "refused file"), headingColor });

	float height = 0.0f;
	for (const Line& line : lines) height += heightOf(line.text);
	const float panelBottom = top + 2.0f * m_refusedPad + height - lineGap;
	dl->AddRectFilled(ImVec2(x - m_refusedPad, top), ImVec2(x + wrap + m_refusedPad, panelBottom), IM_COL32(10, 8, 12, 210));
	dl->AddRectFilled(ImVec2(x - m_refusedPad, top), ImVec2(x - m_refusedPad + 4.0f, panelBottom), IM_COL32(200, 40, 40, 255));
	float y = top + m_refusedPad;
	for (const Line& line : lines)
	{
		dl->AddText(font, m_refusedTextSize, ImVec2(x, y), line.color, line.text.c_str(), nullptr, wrap);
		y += heightOf(line.text);
	}
}

void TitleScene::Dispose()
{
	m_refused.clear();
	m_objects.clear();
	m_fighter = nullptr;
	m_main_camera.reset();
	m_camera = nullptr;
}
