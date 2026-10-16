#include "ImGuiLayer.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../../Engine/Library/imgui/imgui_impl_win32.h"
#include "../../Engine/Library/imgui/imgui_impl_dx11.h"

bool ImGuiLayer::Init(HWND hwnd, ID3D11Device* device, ID3D11DeviceContext* context)
{
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;

	io.Fonts->AddFontDefault();

	const char* hudFontPath = "C:/Windows/Fonts/segoeuib.ttf";
	if (GetFileAttributesA(hudFontPath) != INVALID_FILE_ATTRIBUTES)
	{
		m_hudFont = io.Fonts->AddFontFromFileTTF(hudFontPath, 64.0f);
	}

	ImGui::StyleColorsDark();

	if (!ImGui_ImplWin32_Init(hwnd)) return false;
	if (!ImGui_ImplDX11_Init(device, context)) return false;
	m_initialized = true;

	return true;
}

void ImGuiLayer::Shutdown()
{
	if (!m_initialized) return;
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
	m_initialized = false;
}

void ImGuiLayer::BeginFrame()
{
	if (!m_initialized) return;
	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();
}

void ImGuiLayer::EndFrame()
{
	if (!m_initialized) return;
	ImGui::Render();
	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}
