#pragma once
#include "../../pch.h"

struct ImFont;

class ImGuiLayer
{
public:
	static ImGuiLayer& Get()
	{
		static ImGuiLayer instance;
		return instance;
	}

	bool Init(HWND hwnd, ID3D11Device* device, ID3D11DeviceContext* context);
	void Shutdown();

	void BeginFrame();
	void EndFrame();

	ImFont* GetHudFont() const { return m_hudFont; }
	bool IsDebugVisible() const { return m_showDebug; }
	void ToggleDebug() { m_showDebug = !m_showDebug; }

private:
	ImGuiLayer() = default;

	ImFont* m_hudFont = nullptr;
	bool m_initialized = false;
	bool m_showDebug = false;
};