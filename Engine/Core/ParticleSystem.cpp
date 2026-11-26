#include "ParticleSystem.h"
#include <algorithm>
#include <cmath>

using namespace DirectX;

bool ParticleSystem::Init(ID3D11Device* device, const wchar_t* shaderDir)
{
	std::wstring vsPath = std::wstring(shaderDir) + L"ParticleVS.hlsl";
	std::wstring psPath = std::wstring(shaderDir) + L"ParticlePS.hlsl";

	Microsoft::WRL::ComPtr<ID3DBlob> vsBlob, psBlob, errBlob;
	HRESULT hr = D3DCompileFromFile(vsPath.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", "vs_5_0", 0, 0, &vsBlob, &errBlob);
	if (FAILED(hr))
	{
		MessageBox(nullptr, vsPath.c_str(), L"ParticleSystem: VS compile failed", MB_OK);
		return false;
	}
	hr = D3DCompileFromFile(psPath.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", "ps_5_0", 0, 0, &psBlob, &errBlob);
	if (FAILED(hr))
	{
		MessageBox(nullptr, psPath.c_str(), L"ParticleSystem: PS compile failed", MB_OK);
		return false;
	}
	device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_VS);
	device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_PS);

	D3D11_INPUT_ELEMENT_DESC ied[] = {
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 0,                            D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};
	device->CreateInputLayout(ied, 3, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_layout);

	D3D11_BUFFER_DESC bd = {};
	bd.Usage = D3D11_USAGE_DYNAMIC;
	bd.ByteWidth = sizeof(Vertex) * kMaxParticles * 6; // 2 triangles per spark
	bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	device->CreateBuffer(&bd, nullptr, &m_vertexBuffer);

	// Additive: color is added to what's behind it (premultiplied by alpha in the shader). Sparks = light.
	D3D11_BLEND_DESC blend = {};
	blend.RenderTarget[0].BlendEnable = TRUE;
	blend.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
	blend.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
	blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
	blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
	blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	device->CreateBlendState(&blend, &m_additiveBlend);

	// Test against bodies, but don't write depth: overlapping sparks shouldn't cut each other.
	D3D11_DEPTH_STENCIL_DESC depth = {};
	depth.DepthEnable = TRUE;
	depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	depth.DepthFunc = D3D11_COMPARISON_LESS;
	device->CreateDepthStencilState(&depth, &m_depthReadOnly);

	D3D11_RASTERIZER_DESC rs = {};
	rs.FillMode = D3D11_FILL_SOLID;
	rs.CullMode = D3D11_CULL_NONE; // a camera-facing quad has no reliable winding
	rs.DepthClipEnable = TRUE;
	device->CreateRasterizerState(&rs, &m_noCull);

	m_particles.clear();
	m_particles.reserve(kMaxParticles);
	m_vertices.reserve(kMaxParticles * 6);
	return true;
}

void ParticleSystem::Emit(const SparkBurst& burst)
{
	std::uniform_real_distribution<float> unit(-1.0f, 1.0f);
	std::uniform_real_distribution<float> zeroOne(0.0f, 1.0f);

	XMVECTOR mainDir = XMVector3Normalize(XMLoadFloat3(&burst.direction));
	for (int i = 0; i < burst.count && (int)m_particles.size() < kMaxParticles; ++i)
	{
		// Random direction: the main direction plus a random offset; bigger spread = wider cone.
		XMVECTOR jitter = XMVectorSet(unit(m_rng), unit(m_rng), unit(m_rng), 0.0f);
		XMVECTOR dir = XMVector3Normalize(XMVectorAdd(mainDir, XMVectorScale(jitter, burst.spread)));
		float speed = burst.speedMin + (burst.speedMax - burst.speedMin) * zeroOne(m_rng);

		Particle p{};
		p.position = burst.position;
		XMStoreFloat3(&p.velocity, XMVectorScale(dir, speed));
		p.maxLife = burst.lifeMin + (burst.lifeMax - burst.lifeMin) * zeroOne(m_rng);
		p.life = p.maxLife;
		p.length = burst.length;
		p.width = burst.width;
		p.color = burst.color;
		p.drag = burst.drag;
		p.gravityScale = burst.gravityScale;
		m_particles.push_back(p);
	}
}

void ParticleSystem::EmitRing(const SparkBurst& burst, float alongAxis)
{
	std::uniform_real_distribution<float> zeroOne(0.0f, 1.0f);
	XMVECTOR axis = XMVector3Normalize(XMLoadFloat3(&burst.direction));
	// two directions across the axis
	XMVECTOR helper = fabsf(XMVectorGetY(axis)) > 0.9f ? XMVectorSet(1, 0, 0, 0) : XMVectorSet(0, 1, 0, 0);
	XMVECTOR u = XMVector3Normalize(XMVector3Cross(axis, helper));
	XMVECTOR w = XMVector3Cross(axis, u);
	for (int i = 0; i < burst.count && (int)m_particles.size() < kMaxParticles; ++i)
	{
		float angle = (i + 0.3f * zeroOne(m_rng)) / burst.count * XM_2PI;
		XMVECTOR out = XMVectorAdd(XMVectorScale(u, cosf(angle)), XMVectorScale(w, sinf(angle)));
		float speed = burst.speedMin + (burst.speedMax - burst.speedMin) * zeroOne(m_rng);
		Particle p{};
		p.position = burst.position;
		XMStoreFloat3(&p.velocity, XMVectorScale(XMVectorAdd(out, XMVectorScale(axis, alongAxis)), speed));
		p.maxLife = burst.lifeMin + (burst.lifeMax - burst.lifeMin) * zeroOne(m_rng);
		p.life = p.maxLife;
		p.length = burst.length;
		p.width = burst.width;
		p.color = burst.color;
		p.drag = burst.drag;
		p.gravityScale = burst.gravityScale;
		m_particles.push_back(p);
	}
}

void ParticleSystem::Update(float gameDeltaTime)
{
	for (Particle& p : m_particles)
	{
		const float damping = std::exp(-(p.drag >= 0.0f ? p.drag : drag) * gameDeltaTime);
		p.life -= gameDeltaTime;
		p.velocity.y += gravity * p.gravityScale * gameDeltaTime;
		p.velocity.x *= damping;
		p.velocity.y *= damping;
		p.velocity.z *= damping;
		p.position.x += p.velocity.x * gameDeltaTime;
		p.position.y += p.velocity.y * gameDeltaTime;
		p.position.z += p.velocity.z * gameDeltaTime;
	}

	std::erase_if(m_particles, [](const Particle& p) { return p.life <= 0.0f;});
}

void ParticleSystem::Draw(ID3D11DeviceContext* context, const DirectX::XMFLOAT3& cameraPos)
{
	if (m_particles.empty()) return;

	m_vertices.clear();
	XMVECTOR cam = XMLoadFloat3(&cameraPos);
	for (const Particle& p : m_particles)
	{
		XMVECTOR head = XMLoadFloat3(&p.position);
		XMVECTOR vel = XMLoadFloat3(&p.velocity);
		float speed = XMVectorGetX(XMVector3Length(vel));
		XMVECTOR dir = speed > FLT_EPSILON ? XMVectorScale(vel, 1.0f / speed) : XMVectorSet(0, 1, 0, 0);

		float t = std::clamp(p.life / p.maxLife, 0.0f, 1.0f);
		float stretch = std::clamp(speed / 10.0f, 0.15f, 1.5f);
		XMVECTOR tail = XMVectorSubtract(head, XMVectorScale(dir, p.length * stretch));

		XMVECTOR toCam = XMVector3Normalize(XMVectorSubtract(cam, head));
		XMVECTOR side = XMVector3Cross(dir, toCam);
		if (XMVectorGetX(XMVector3LengthSq(side)) < FLT_EPSILON) side = XMVectorSet(1, 0, 0, 0);
		side = XMVectorScale(XMVector3Normalize(side), p.width * 0.5f * (0.4f + 0.6f * t)); //thinner rate

		XMFLOAT4 c = p.color;
		c.w *= t; //fade out
		// R03: the colour is picked like a texture (sRGB) -> linear light, times the HDR brightness
		c.x = powf(c.x, 2.2f) * emissive; c.y = powf(c.y, 2.2f) * emissive; c.z = powf(c.z, 2.2f) * emissive;

		Vertex v[4];
		XMStoreFloat3(&v[0].position, XMVectorSubtract(tail, side));
		v[0].uv = { 0.0f ,0.0f };
		XMStoreFloat3(&v[1].position, XMVectorAdd(tail, side));
		v[1].uv = { 1.0f ,0.0f };
		XMStoreFloat3(&v[2].position, XMVectorSubtract(head, side));
		v[2].uv = { 0.0f ,1.0f };
		XMStoreFloat3(&v[3].position, XMVectorAdd(head, side));
		v[3].uv = { 1.0f ,1.0f };
		for (Vertex& vertex : v) vertex.color = c;

		m_vertices.push_back(v[0]);
		m_vertices.push_back(v[1]);
		m_vertices.push_back(v[2]);

		m_vertices.push_back(v[2]);
		m_vertices.push_back(v[1]);
		m_vertices.push_back(v[3]);
	}

	D3D11_MAPPED_SUBRESOURCE mapped = {};
	context->Map(m_vertexBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
	memcpy(mapped.pData, m_vertices.data(), sizeof(Vertex) * m_vertices.size());
	context->Unmap(m_vertexBuffer.Get(), 0);

	UINT stride = sizeof(Vertex), offset = 0;
	float blendFactor[4] = { 0, 0, 0, 0 };
	context->IASetInputLayout(m_layout.Get());
	context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->VSSetShader(m_VS.Get(), nullptr, 0);
	context->PSSetShader(m_PS.Get(), nullptr, 0);
	context->OMSetBlendState(m_additiveBlend.Get(), blendFactor, 0xffffffff);
	context->OMSetDepthStencilState(m_depthReadOnly.Get(), 0);
	context->RSSetState(m_noCull.Get());

	context->Draw((UINT)m_vertices.size(), 0);

	// Back to the defaults everything else expects (same as MeshRenderer does after its alpha path).
	context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
	context->OMSetDepthStencilState(nullptr, 0);
	context->RSSetState(nullptr);
}
