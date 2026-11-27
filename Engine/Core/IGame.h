#pragma once
#include "../pch.h"
#include "../Core/Renderer.h"

class IGame
{
public:
	virtual ~IGame() = default;
	virtual void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height) = 0;
	virtual void Update(uint64_t deltaTime) = 0;
	virtual void Draw(uint64_t deltaTime) = 0;
	virtual void Dispose() = 0;
	// once, right after ImGui is created and before its first frame: the only point where a tool (the editor) can
	// load its own fonts (the font atlas is locked during a frame) and replace the default style. The game has none.
	virtual void OnImGuiReady() {}
};

IGame* CreateGame();