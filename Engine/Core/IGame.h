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
	virtual void OnImGuiReady() {}
};

IGame* CreateGame();