#pragma once
#include "../Types.h"
#include "ShadowMap.h"
#include "PostProcess.h"
#include "LookProfile.h"
#include <map>
#include <vector>

class GameObject;
class Skybox;

struct FrameView
{
	DirectX::XMMATRIX view = DirectX::XMMatrixIdentity();
	DirectX::XMMATRIX projection = DirectX::XMMatrixIdentity();
	DirectX::XMFLOAT3 cameraPos{};
	float nearZ = 0.1f, farZ = 10000.0f;
	const LookProfile* look = nullptr;
	float saturation = 1.0f;
	bool hasFocus = false;
	DirectX::XMFLOAT3 focusPoint{};
	DirectX::XMFLOAT3 shadowCenter{};
	Skybox* sky = nullptr;
	EdgeEcho echo;
};

class Renderer
{
public:
	bool Init(ID3D11Device* device, ID3D11DeviceContext* context, UINT width, UINT height, UINT depthSamples);
	bool Resize(UINT width, UINT height);

	void SetLookFolder(const std::string& folder) { m_lookFolder = folder; }
	LookProfile& Look(const std::string& name);
	bool SaveLook(const std::string& name);
	bool ReloadLook(const std::string& name);
	bool LoadPresetInto(const std::string& name, const std::string& presetFile);
	std::vector<std::string> ListPresets() const;

	void BeginView(const FrameView& view, const std::vector<GameObject*>& shadowCasters);
	void DrawObject(GameObject* object);
	void UpdateObject(ID3D11DeviceContext* context, DirectX::XMMATRIX world, float fade = 1.0f);
	void EndView();

	void SetSceneDepth(ID3D11DepthStencilView* readOnly, ID3D11ShaderResourceView* srv) { m_sceneDepthReadOnly = readOnly; m_sceneDepthSrv = srv; }
	ID3D11DepthStencilView* SceneDepthReadOnly() const { return m_sceneDepthReadOnly; }
	ID3D11ShaderResourceView* SceneDepthSrv() const { return m_sceneDepthSrv; }

	void FinishFrame(ID3D11ShaderResourceView* hdr, ID3D11ShaderResourceView* depth, ID3D11RenderTargetView* backBuffer,
		float frameSeconds);

	int m_materialDebugView = 0;
	void DrawRenderDebugUI();
	unsigned GetShadowMapSize() const { return m_shadow.GetSize(); }

private:
	void UploadFrame(const FrameView& view, const LookProfile& look, DirectX::XMMATRIX shaderView, DirectX::XMMATRIX shaderProjection,
		DirectX::XMFLOAT3 cameraPos, bool cameraPass);

	ID3D11Device* m_device = nullptr;
	ID3D11DeviceContext* m_context = nullptr;
	ID3D11DepthStencilView* m_sceneDepthReadOnly = nullptr;
	ID3D11ShaderResourceView* m_sceneDepthSrv = nullptr;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_frameBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_objectBuffer;
	ShadowMap m_shadow;
	PostProcess m_post;
	std::string m_lookFolder;
	std::map<std::string, LookProfile> m_looks;

	const LookProfile* m_frameLook = nullptr;
	PostView m_postView;
	bool m_havePostView = false;
	LookProfile m_defaultLook;
	bool m_saidNoLook = false;
};
