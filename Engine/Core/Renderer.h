#pragma once
#include "../Types.h"
#include "ShadowMap.h"
#include "PostProcess.h"
#include "LookProfile.h"
#include <map>
#include <vector>

class GameObject;
class Skybox;

// R09 one view of the scene, described by the scene, drawn by the Renderer (per-view data, ビュー情報).
// Before R09 each scene did the renderer's work itself (shadow pass, frame constants, sky, post camera) through
// "used once" setters that had to be called in the right order. Now a scene only says WHAT to draw.
struct FrameView
{
	DirectX::XMMATRIX view = DirectX::XMMatrixIdentity();       // as CameraComponent gives them (transposed
	DirectX::XMMATRIX projection = DirectX::XMMatrixIdentity(); // for the shader)
	DirectX::XMFLOAT3 cameraPos{};
	float nearZ = 0.1f, farZ = 10000.0f;
	const LookProfile* look = nullptr;  // required: sun, sky, fog, shadows, post
	float saturation = 1.0f;            // per view: the slow-mo / player-down colour drain
	bool hasFocus = false;              // a subject (the fighters): the shadow box + depth of field follow it
	DirectX::XMFLOAT3 focusPoint{};     // where the depth of field focuses (eye height on the fighters)
	DirectX::XMFLOAT3 shadowCenter{};   // where the shadow box is centred (their feet: the shadows fall there)
	Skybox* sky = nullptr;              // drawn first, and reflected by the lit materials (none = no reflections)
	EdgeEcho echo;                      // D-45 screen-edge echo, per view (strength 0 = off)
};

// R09 the scene pipeline (レンダーパイプライン). Owns the frame constants, the shadow map, the post-process and
// the look profiles. Per frame, in this fixed order:
//   scene: BeginView(view, casters) -> DrawObject(...) per object -> its own extras (particles, debug lines)
//          -> EndView()
//   Main:  FinishFrame(...) after the MSAA resolve: post-process onto the back buffer
// (A full frame graph, Frostbite's FrameGraph / UE's RDG, is the AAA answer for many passes; for this game's
// handful of fixed passes a fixed pipeline is the right size.)
class Renderer
{
public:
	bool Init(ID3D11Device* device, ID3D11DeviceContext* context, UINT width, UINT height, UINT depthSamples);
	bool Resize(UINT width, UINT height);

	// ---- look profiles (JSON assets) ----
	void SetLookFolder(const std::string& folder) { m_lookFolder = folder; } // e.g. "Game/Assets/Look/"
	LookProfile& Look(const std::string& name);  // <folder><name>.look.json, loaded on first use, then shared
	bool SaveLook(const std::string& name);
	bool ReloadLook(const std::string& name);    // drop unsaved edits: back to the file
	bool LoadPresetInto(const std::string& name, const std::string& presetFile); // a preset replaces the profile (unsaved)
	std::vector<std::string> ListPresets() const; // <folder>presets/*.look.json

	// ---- one view ----
	void BeginView(const FrameView& view, const std::vector<GameObject*>& shadowCasters);
	void DrawObject(GameObject* object);                                    // its world matrix + its MeshRenderer
	void UpdateObject(ID3D11DeviceContext* context, DirectX::XMMATRIX world, float fade = 1.0f); // for extras drawn by hand
	void EndView();

	// ---- the scene depth for this frame's extras (VFX soft particles). Main hands it in every frame (a resize
	// re-creates the views: nothing may keep them across frames) ----
	void SetSceneDepth(ID3D11DepthStencilView* readOnly, ID3D11ShaderResourceView* srv) { m_sceneDepthReadOnly = readOnly; m_sceneDepthSrv = srv; }
	ID3D11DepthStencilView* SceneDepthReadOnly() const { return m_sceneDepthReadOnly; }
	ID3D11ShaderResourceView* SceneDepthSrv() const { return m_sceneDepthSrv; }

	// ---- end of frame (Main.cpp, after the MSAA resolve) ----
	void FinishFrame(ID3D11ShaderResourceView* hdr, ID3D11ShaderResourceView* depth, ID3D11RenderTargetView* backBuffer,
		float frameSeconds);

	// ---- debug ----
	int m_materialDebugView = 0;   // LitCommon.hlsli views (0 = lit); a debug toggle, not saved
	void DrawRenderDebugUI();      // post views, material views, shadow map preview, GPU timings
	unsigned GetShadowMapSize() const { return m_shadow.GetSize(); }

private:
	void UploadFrame(const FrameView& view, const LookProfile& look, DirectX::XMMATRIX shaderView, DirectX::XMMATRIX shaderProjection,
		DirectX::XMFLOAT3 cameraPos, bool cameraPass);

	ID3D11Device* m_device = nullptr;
	ID3D11DeviceContext* m_context = nullptr;
	ID3D11DepthStencilView* m_sceneDepthReadOnly = nullptr; // this frame only (SetSceneDepth)
	ID3D11ShaderResourceView* m_sceneDepthSrv = nullptr;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_frameBuffer;  // SLOT_CB_FRAME
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_objectBuffer; // SLOT_CB_OBJECT
	ShadowMap m_shadow;
	PostProcess m_post;
	std::string m_lookFolder;
	std::map<std::string, LookProfile> m_looks;

	// this frame
	const LookProfile* m_frameLook = nullptr; // the last view's look: its post settings finish the frame
	PostView m_postView;
	bool m_havePostView = false;
	LookProfile m_defaultLook;   // a view without a look (a scene bug) still draws, with the defaults
	bool m_saidNoLook = false;
};
