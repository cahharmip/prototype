#pragma once
#pragma once
#include "../../Engine/Core/BaseScene.h"
#include "../Camera/MainCamera.h"

class TitleScene : public BaseScene {
public:
	void Init(ID3D11Device* device, ID3D11DeviceContext* context, Renderer* renderer, UINT width, UINT height) override;
	void Update(uint64_t deltaTime) override;
	void Draw(uint64_t deltaTime) override;
	void Dispose() override;
private:
	std::unique_ptr<MainCamera>				 m_main_camera = nullptr;
	CameraComponent* m_camera = nullptr; //cache camera
};