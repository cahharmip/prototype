#pragma once
#include "../Engine/Core/IGame.h"
#include "Scene/FightTuning.h"

class Game : public IGame
{
public:
	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height) override;
	void Update(uint64_t deltaTime) override;
	void Draw(uint64_t deltaTime) override;
	void Dispose() override;
private:
	// R09: the fight's game-side tuning, ONE object handed to the fight and the look-dev scene (they share it)
	FightTuning m_fightTuning;
};