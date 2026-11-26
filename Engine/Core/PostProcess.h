#pragma once
#include "../pch.h"

// R01 HDR pipeline, last step of the frame: the scene is lit into a float (HDR) target, then this pass maps
// it to the 8-bit back buffer:
//   exposure (EV, like a camera) -> tone map (rolls bright values off instead of clipping) -> sRGB encode.
// ImGui (HUD + F1) draws after this, straight onto the back buffer, so the UI colours are untouched.
class PostProcess
{
public:
	static PostProcess& Get()
	{
		static PostProcess instance;
		return instance;
	}

	enum class Operator : int { Clamp = 0, AcesHill = 1, KhronosNeutral = 2 };

	bool Init(ID3D11Device* device);
	// hdr = the resolved (single-sample) scene; the back buffer must already be the bound render target
	void Apply(ID3D11DeviceContext* context, ID3D11ShaderResourceView* hdr);
	void DrawTuningUI();

	// TUNE
	float m_exposureEV = 0.6f;               // +1 EV = twice as bright, before the tone map
	Operator m_operator = Operator::AcesHill;

private:
	PostProcess() = default;

	struct alignas(16) Constants
	{
		float exposure;  // 2^EV, applied in the shader
		int op;
		float pad[2];
	};

	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_cb;
	bool m_ready = false;
};
