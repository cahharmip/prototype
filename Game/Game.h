#pragma once
#include "../Engine/Core/IGame.h"

class Game : public IGame
{
public:
	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height) override;
	void Update(uint64_t deltaTime) override;
	void Draw(uint64_t deltaTime) override;
	void Dispose() override;
};