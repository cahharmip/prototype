#include "ParticleSystem.h"
#include "../Shader/ShaderSlots.hlsli"
#include <algorithm>
#include <cmath>

using namespace DirectX;

namespace
{
	float Lerp(float a, float b, float t) { return a + (b - a) * t; }
	// colours are picked like sRGB swatches (ImGui, JSON): to linear light before the HDR brightness
	XMFLOAT4 ToLinear(XMFLOAT4 c, float brightness)
	{
		return { powf((std::max)(c.x, 0.0f), 2.2f) * brightness, powf((std::max)(c.y, 0.0f), 2.2f) * brightness,
			powf((std::max)(c.z, 0.0f), 2.2f) * brightness, c.w };
	}
}

float LifeCurve::Eval(float life) const
{
	if (count <= 1 || life <= t[0]) return v[0];
	for (int i = 1; i < count; ++i)
	{
		if (life <= t[i])
		{
			const float span = (std::max)(t[i] - t[i - 1], 1e-5f);
			return Lerp(v[i - 1], v[i], (life - t[i - 1]) / span);
		}
	}
	return v[count - 1];
}

XMFLOAT4 ColorCurve::Eval(float life) const
{
	if (count <= 1 || life <= t[0]) return v[0];
	for (int i = 1; i < count; ++i)
	{
		if (life <= t[i])
		{
			const float k = (life - t[i - 1]) / (std::max)(t[i] - t[i - 1], 1e-5f);
			return { Lerp(v[i - 1].x, v[i].x, k), Lerp(v[i - 1].y, v[i].y, k), Lerp(v[i - 1].z, v[i].z, k), Lerp(v[i - 1].w, v[i].w, k) };
		}
	}
	return v[count - 1];
}

bool ParticleSystem::Init(ID3D11Device* device, const wchar_t* shaderDir)
{
	std::wstring vsPath = std::wstring(shaderDir) + L"ParticleVS.hlsl";
	std::wstring psPath = std::wstring(shaderDir) + L"ParticlePS.hlsl";

	Microsoft::WRL::ComPtr<ID3DBlob> vsBlob, psBlob, psMsBlob, errBlob;
	HRESULT hr = D3DCompileFromFile(vsPath.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", "vs_5_0", 0, 0, &vsBlob, &errBlob);
	if (FAILED(hr))
	{
		MessageBox(nullptr, vsPath.c_str(), L"ParticleSystem: VS compile failed", MB_OK);
		return false;
	}
	// two pixel shaders: the scene depth they soften against is a multisampled texture or a plain one
	const D3D_SHADER_MACRO plain[] = { { "DEPTH_MS", "0" }, { nullptr, nullptr } };
	const D3D_SHADER_MACRO ms[] = { { "DEPTH_MS", "1" }, { nullptr, nullptr } };
	hr = D3DCompileFromFile(psPath.c_str(), plain, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", "ps_5_0", 0, 0, &psBlob, &errBlob);
	if (SUCCEEDED(hr)) hr = D3DCompileFromFile(psPath.c_str(), ms, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", "ps_5_0", 0, 0, &psMsBlob, &errBlob);
	if (FAILED(hr))
	{
		if (errBlob) Debug::Log(L"ParticlePS: " + std::wstring((const char*)errBlob->GetBufferPointer(), (const char*)errBlob->GetBufferPointer() + errBlob->GetBufferSize()) + L"\n");
		MessageBox(nullptr, psPath.c_str(), L"ParticleSystem: PS compile failed", MB_OK);
		return false;
	}
	device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_VS);
	device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_PS);
	device->CreatePixelShader(psMsBlob->GetBufferPointer(), psMsBlob->GetBufferSize(), nullptr, &m_PSms);

	D3D11_INPUT_ELEMENT_DESC ied[] = {
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 0,                            D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT,       0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 2, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};
	device->CreateInputLayout(ied, (UINT)std::size(ied), vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_layout);

	D3D11_BUFFER_DESC bd = {};
	bd.Usage = D3D11_USAGE_DYNAMIC;
	bd.ByteWidth = sizeof(Vertex) * kMaxParticles * 6; // 2 triangles per particle
	bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	device->CreateBuffer(&bd, nullptr, &m_vertexBuffer);

	D3D11_BUFFER_DESC cb = {};
	cb.Usage = D3D11_USAGE_DYNAMIC;
	cb.ByteWidth = sizeof(ParticleConstants);
	cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	cb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	device->CreateBuffer(&cb, nullptr, &m_constants);

	// Premultiplied alpha: result = src.rgb + dst.rgb x (1 - src.a). The shader writes colour x coverage, and
	// alpha = coverage x (1 - additive): additive 1 -> alpha 0 -> pure add (the old spark blend, same pixels);
	// additive 0 -> a normal "over" (dust hides what's behind). Both in one state, one draw.
	D3D11_BLEND_DESC blend = {};
	blend.RenderTarget[0].BlendEnable = TRUE;
	blend.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
	blend.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
	blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
	blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	device->CreateBlendState(&blend, &m_premultipliedBlend);

	// Test against bodies, but don't write depth: overlapping particles shouldn't cut each other.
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

	// The atlas sampler: CLAMP (a cell at the sheet's edge never wraps to the far side) and mips 0..3 only: a cell is
	// 128 px with a 4 px empty gutter, at mip 3 the gutter is half a pixel; deeper mips would mix neighbouring frames.
	D3D11_SAMPLER_DESC sd = {};
	sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	sd.MaxLOD = 3.0f;
	sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
	device->CreateSamplerState(&sd, &m_atlasSampler);

	m_looks.clear();
	ParticleLook streak; // look 0: the procedural spark streak (no texture), exactly the old particle
	streak.sheet = -1;
	streak.quad = ParticleLook::Quad::Velocity;
	streak.additive = 1.0f;
	streak.keepColor = false; // as before: the slow-mo drains it like everything else
	m_looks.push_back(streak);

	m_particles.clear();
	m_particles.reserve(kMaxParticles);
	m_vertices.reserve(kMaxParticles * 6);
	return true;
}

bool ParticleSystem::LoadAtlas(ID3D11Device* device, const std::string& pngPath)
{
	// masks, not colours: read as stored (linear), the colour comes from the curves
	m_hasAtlas = false; // a failed (re)load never leaves textured spawns pointing at a stale / missing sheet
	if (!m_atlasTexture.Load(device, pngPath, false))
	{
		Debug::Log(L"ParticleSystem: atlas not loaded (textured effects draw nothing)\n");
		return false;
	}
	m_hasAtlas = true;
	return true;
}

void ParticleSystem::ResetLooks()
{
	m_looks.resize(1); // keep the streak
	std::erase_if(m_particles, [](const Particle& p) { return p.look != 0; }); // their look is gone: no dangling index
}

float ParticleSystem::CurrentSize(const Particle& p) const
{
	if (p.look == 0) return 0.0f; // streaks are thin: never "big"
	const ParticleLook& look = m_looks[p.look];
	const float age = 1.0f - std::clamp(p.life / p.maxLife, 0.0f, 1.0f);
	// its longest side, as it is NOW; the velocityStretch tail is left out: a thin streak costs little fill however long
	return p.size * look.size.Eval(age) * (std::max)(1.0f, look.aspect);
}

void ParticleSystem::EnforceBigBudget()
{
	m_big.clear();
	for (uint32_t i = 0; i < (uint32_t)m_particles.size(); ++i)
		if (m_particles[i].life > 0.0f && CurrentSize(m_particles[i]) >= bigSize) m_big.push_back(i); // dead ones go anyway
	const int over = (int)m_big.size() - (std::max)(bigBudget, 0);
	if (over <= 0) return;
	// the `over` oldest (lowest serial) go: partial sort, O(n)
	std::nth_element(m_big.begin(), m_big.begin() + (over - 1), m_big.end(),
		[this](uint32_t a, uint32_t b) { return m_particles[a].serial < m_particles[b].serial; });
	for (int k = 0; k < over; ++k) m_particles[m_big[k]].life = 0.0f; // erased below with the dead
	m_evicted += over;
}

bool ParticleSystem::Push(Particle p)
{
	p.serial = m_serial++;
	if ((int)m_particles.size() >= kMaxParticles)
	{
		++m_refused;
		return false;
	}
	m_particles.push_back(p);
	return true;
}

void ParticleSystem::Emit(const SparkBurst& burst, std::mt19937* rng)
{
	std::mt19937& r = rng != nullptr ? *rng : m_rng;
	std::uniform_real_distribution<float> unit(-1.0f, 1.0f);
	std::uniform_real_distribution<float> zeroOne(0.0f, 1.0f);

	XMVECTOR mainDir = XMVector3Normalize(XMLoadFloat3(&burst.direction));
	for (int i = 0; i < burst.count; ++i) // every spark draws its numbers even when the buffer is full (deterministic per seed)
	{
		// Random direction: the main direction plus a random offset; bigger spread = wider cone.
		XMVECTOR jitter = XMVectorSet(unit(r), unit(r), unit(r), 0.0f);
		XMVECTOR dir = XMVector3Normalize(XMVectorAdd(mainDir, XMVectorScale(jitter, burst.spread)));
		float speed = burst.speedMin + (burst.speedMax - burst.speedMin) * zeroOne(r);

		Particle p{};
		p.position = burst.position;
		XMStoreFloat3(&p.velocity, XMVectorScale(dir, speed));
		p.maxLife = burst.lifeMin + (burst.lifeMax - burst.lifeMin) * zeroOne(r);
		p.life = p.maxLife;
		p.length = burst.length;
		p.width = burst.width;
		p.color = burst.color;
		p.drag = burst.drag;
		p.gravityScale = burst.gravityScale;
		Push(p);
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
	for (int i = 0; i < burst.count; ++i) // every streak draws its numbers even when the buffer is full (deterministic per seed)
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
		Push(p);
	}
}

void ParticleSystem::Spawn(const ParticleSpawn& s)
{
	if (s.look <= 0 || s.look >= (int)m_looks.size() || s.life <= 0.0f) return;
	// no texture to draw it with (unknown sheet, atlas missing): don't spend the budget on an invisible particle
	const int sheet = m_looks[s.look].sheet;
	if (!m_hasAtlas || sheet < 0 || sheet >= (int)m_sheets.size()) return;
	Particle p{};
	p.position = s.position;
	p.velocity = s.velocity;
	p.maxLife = p.life = s.life;
	p.color = s.tint;
	p.drag = s.drag;
	p.gravityScale = s.gravityScale;
	p.look = s.look;
	p.axis = s.axis;
	p.size = s.size;
	p.rotation = s.rotation;
	p.spin = s.spin;
	p.startFrame = s.startFrame;
	Push(p);
}

void ParticleSystem::Update(float gameDeltaTime, float realDeltaTime)
{
	for (Particle& p : m_particles)
	{
		const ParticleLook& look = m_looks[p.look];
		const float dt = look.clock == ParticleLook::Clock::Real ? realDeltaTime : gameDeltaTime;
		const float damping = std::exp(-(p.drag >= 0.0f ? p.drag : drag) * dt);
		p.life -= dt;
		p.velocity.y += gravity * p.gravityScale * dt;
		p.velocity.x *= damping;
		p.velocity.y *= damping;
		p.velocity.z *= damping;
		p.position.x += p.velocity.x * dt;
		p.position.y += p.velocity.y * dt;
		p.position.z += p.velocity.z * dt;
		p.rotation += p.spin * dt;
	}
	EnforceBigBudget();

	std::erase_if(m_particles, [](const Particle& p) { return p.life <= 0.0f; });
}

void ParticleSystem::BuildQuad(const Particle& p, FXMVECTOR cam)
{
	const ParticleLook& look = m_looks[p.look];
	const float t = std::clamp(p.life / p.maxLife, 0.0f, 1.0f); // 1 at birth -> 0 at death
	const float age = 1.0f - t;
	XMVECTOR pos = XMLoadFloat3(&p.position);
	XMVECTOR toCam = XMVectorSubtract(cam, pos);
	const float camDist = XMVectorGetX(XMVector3Length(toCam));
	toCam = camDist > 1e-5f ? XMVectorScale(toCam, 1.0f / camDist) : XMVectorSet(0, 0, 1, 0);

	XMVECTOR center, ex, ey; // corner(u, v) = center + (2u - 1) ex + (2v - 1) ey
	XMFLOAT4 color;
	XMFLOAT4 params{ 0.0f, look.additive, 0.0f, 0.0f };
	XMFLOAT2 uvA0{ 0, 0 }, uvA1{ 1, 1 }, uvB0{ 0, 0 }, uvB1{ 1, 1 };

	if (p.look == 0)
	{
		// the old spark streak, unchanged: tail -> head along the velocity, thinner and fainter as it dies
		XMVECTOR vel = XMLoadFloat3(&p.velocity);
		float speed = XMVectorGetX(XMVector3Length(vel));
		XMVECTOR dir = speed > FLT_EPSILON ? XMVectorScale(vel, 1.0f / speed) : XMVectorSet(0, 1, 0, 0);
		float stretch = std::clamp(speed / 10.0f, 0.15f, 1.5f);
		XMVECTOR tail = XMVectorSubtract(pos, XMVectorScale(dir, p.length * stretch));
		XMVECTOR side = XMVector3Cross(dir, toCam);
		if (XMVectorGetX(XMVector3LengthSq(side)) < FLT_EPSILON) side = XMVectorSet(1, 0, 0, 0);
		side = XMVectorScale(XMVector3Normalize(side), p.width * 0.5f * (0.4f + 0.6f * t)); //thinner rate
		center = XMVectorScale(XMVectorAdd(pos, tail), 0.5f);
		ex = side;                                              // u across
		ey = XMVectorScale(XMVectorSubtract(pos, tail), 0.5f);  // v: tail 0 -> head 1
		color = p.color;
		color.w *= t; //fade out
		color = ToLinear(color, emissive); // sRGB pick -> linear light, times the HDR brightness
		params.w = 0.0f;
	}
	else
	{
		const float size = p.size * look.size.Eval(age);
		const float half = size * 0.5f;
		XMFLOAT4 c = look.color.Eval(age);
		c = { c.x * p.color.x, c.y * p.color.y, c.z * p.color.z, c.w * p.color.w * look.alpha.Eval(age) };
		// near the camera: fade out before the quad fills the screen (or crosses the near plane)
		if (look.nearFade > 0.0f) c.w *= std::clamp((camDist - half * (std::max)(1.0f, look.aspect)) / look.nearFade, 0.0f, 1.0f);
		color = ToLinear(c, look.emissive);
		center = pos;
		const float rot = XMConvertToRadians(p.rotation);
		const float cr = cosf(rot), sr = sinf(rot);
		switch (look.quad)
		{
		case ParticleLook::Quad::Billboard:
		case ParticleLook::Quad::Plane:
		{
			XMVECTOR right, down;
			if (look.quad == ParticleLook::Quad::Billboard)
			{
				// faces the camera, its "up" kept near world up (fire rises on screen, whatever the camera does)
				XMVECTOR worldUp = fabsf(XMVectorGetY(toCam)) > 0.98f ? XMVectorSet(0, 0, 1, 0) : XMVectorSet(0, 1, 0, 0);
				right = XMVector3Normalize(XMVector3Cross(worldUp, toCam));
				down = XMVector3Cross(right, toCam);
			}
			else
			{
				XMVECTOR n = XMVector3Normalize(XMLoadFloat3(&p.axis)); // flat on the plane with this normal
				XMVECTOR helper = fabsf(XMVectorGetY(n)) > 0.9f ? XMVectorSet(1, 0, 0, 0) : XMVectorSet(0, 1, 0, 0);
				right = XMVector3Normalize(XMVector3Cross(helper, n));
				down = XMVector3Cross(n, right);
			}
			ex = XMVectorScale(XMVectorAdd(XMVectorScale(right, cr), XMVectorScale(down, sr)), half);
			ey = XMVectorScale(XMVectorSubtract(XMVectorScale(down, cr), XMVectorScale(right, sr)), half);
			break;
		}
		case ParticleLook::Quad::Axis:
		case ParticleLook::Quad::Velocity:
		{
			XMVECTOR along = look.quad == ParticleLook::Quad::Axis ? XMLoadFloat3(&p.axis) : XMLoadFloat3(&p.velocity);
			if (XMVectorGetX(XMVector3LengthSq(along)) < 1e-8f) along = XMVectorSet(0, 1, 0, 0);
			along = XMVector3Normalize(along);
			XMVECTOR side = XMVector3Cross(along, toCam);
			// looking straight down the axis: the long side collapses to a dot; keep it a square instead
			if (XMVectorGetX(XMVector3LengthSq(side)) < 1e-6f) side = XMVector3Cross(XMVectorSet(0, 1, 0, 0), toCam);
			side = XMVector3Normalize(side);
			// the velocityStretch only adds a tail: the head stays where the particle is, so a spray starts AT its origin
			// instead of poking back through it
			const float tail = look.quad == ParticleLook::Quad::Velocity ? look.velocityStretch * XMVectorGetX(XMVector3Length(XMLoadFloat3(&p.velocity))) : 0.0f;
			center = XMVectorSubtract(pos, XMVectorScale(along, tail * 0.5f + look.pivot * half * look.aspect));
			ex = XMVectorScale(along, half * look.aspect + tail * 0.5f); // image x = the long side (wind streaks run along +x)
			ey = XMVectorScale(side, half);
			break;
		}
		}

		const bool textured = look.sheet >= 0 && look.sheet < (int)m_sheets.size() && m_hasAtlas;
		if (!textured) return; // no sheet (atlas missing): draw nothing rather than a white square
		const SheetRegion& sheet = m_sheets[look.sheet];
		const int frames = (std::max)(sheet.frames, 1);
		// randomFrame: start on a random cell (fps 0: HOLD it: one of the flash's 4 stars); else frame 0. Then fps,
		// or the whole sheet over the life (fps 0, no random start: a puff that billows and thins as it dies)
		const float start = look.randomStartFrame ? (std::min)(floorf(p.startFrame * frames), (float)(frames - 1)) : 0.0f;
		float f = look.fps > 0.0f ? start + (p.maxLife - p.life) * look.fps : (look.randomStartFrame ? start : age * (frames - 1));
		int a, b;
		float blendK;
		if (sheet.loop)
		{
			f = fmodf(f, (float)frames);
			if (f < 0.0f) f += frames;
			a = (int)f; b = (a + 1) % frames; blendK = f - a;
		}
		else
		{
			f = std::clamp(f, 0.0f, (float)(frames - 1));
			a = (int)f; b = (std::min)(a + 1, frames - 1); blendK = f - a;
		}
		if (!look.frameBlend) blendK = 0.0f;
		auto cell = [&sheet](int i, XMFLOAT2& c0, XMFLOAT2& c1)
		{
			c0 = { sheet.u0 + (i % sheet.cols) * sheet.du, sheet.v0 + (i / sheet.cols) * sheet.dv };
			c1 = { c0.x + sheet.du, c0.y + sheet.dv };
		};
		cell(a, uvA0, uvA1);
		cell(b, uvB0, uvB1);
		params.x = blendK;
		params.z = look.softDistance > 0.0f ? 1.0f / look.softDistance : 0.0f;
		params.w = 1.0f + (look.keepColor ? 2.0f : 0.0f);
	}

	if (look.cameraOffset > 0.0f && camDist > kMinCameraGap)
	{
		// every corner slides along its own view ray (a scale about the camera), so the image does not move or
		// change size; only its depth comes nearer. Never closer than the gap: no quad through the near plane
		const float k = (camDist - (std::min)(look.cameraOffset, camDist - kMinCameraGap)) / camDist;
		center = XMVectorAdd(cam, XMVectorScale(XMVectorSubtract(center, cam), k));
		ex = XMVectorScale(ex, k);
		ey = XMVectorScale(ey, k);
	}

	auto corner = [&](float u, float v) -> Vertex
	{
		Vertex out{};
		XMStoreFloat3(&out.position, XMVectorAdd(center, XMVectorAdd(XMVectorScale(ex, 2.0f * u - 1.0f), XMVectorScale(ey, 2.0f * v - 1.0f))));
		out.uvA = { Lerp(uvA0.x, uvA1.x, u), Lerp(uvA0.y, uvA1.y, v) };
		out.uvB = { Lerp(uvB0.x, uvB1.x, u), Lerp(uvB0.y, uvB1.y, v) };
		out.color = color;
		out.params = params;
		return out;
	};
	const Vertex v00 = corner(0, 0), v10 = corner(1, 0), v01 = corner(0, 1), v11 = corner(1, 1);
	m_vertices.push_back(v00); m_vertices.push_back(v10); m_vertices.push_back(v01);
	m_vertices.push_back(v01); m_vertices.push_back(v10); m_vertices.push_back(v11);
}

void ParticleSystem::Draw(ID3D11DeviceContext* context, const DirectX::XMFLOAT3& cameraPos, const ParticleDepthInputs& depthIn)
{
	if (m_particles.empty()) return;

	m_vertices.clear();
	XMVECTOR cam = XMLoadFloat3(&cameraPos);

	// back to front, but only when something covers (additive < 1): pure light adds up in any order
	m_order.resize(m_particles.size());
	for (uint32_t i = 0; i < (uint32_t)m_order.size(); ++i) m_order[i] = i;
	bool needSort = false;
	for (const Particle& p : m_particles) if (m_looks[p.look].additive < 1.0f) { needSort = true; break; }
	if (needSort)
	{
		std::vector<float>& dist = m_sortKey;
		dist.resize(m_particles.size());
		for (size_t i = 0; i < m_particles.size(); ++i)
		{
			const float d = XMVectorGetX(XMVector3LengthSq(XMVectorSubtract(XMLoadFloat3(&m_particles[i].position), cam)));
			dist[i] = std::isfinite(d) ? d : 0.0f; // a NaN would break the sort's ordering (undefined behaviour)
		}
		// stable on spawn order: two particles at the same spot (a ring and its flash) never swap frame to frame
		std::sort(m_order.begin(), m_order.end(), [&](uint32_t a, uint32_t b)
			{
				if (dist[a] != dist[b]) return dist[a] > dist[b];
				return m_particles[a].serial < m_particles[b].serial;
			});
	}
	for (uint32_t i : m_order) BuildQuad(m_particles[i], cam);
	if (m_vertices.empty()) return;

	D3D11_MAPPED_SUBRESOURCE mapped = {};
	context->Map(m_vertexBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
	memcpy(mapped.pData, m_vertices.data(), sizeof(Vertex) * m_vertices.size());
	context->Unmap(m_vertexBuffer.Get(), 0);

	// soft particles: the scene depth is read while it stays bound for the depth TEST, which D3D allows only through
	// a read-only depth view (a writable one would unbind the texture and every soft particle would vanish)
	const bool soft = depthIn.readOnlyDepth != nullptr && depthIn.depth != nullptr;
	bool msDepth = false;
	if (soft)
	{
		D3D11_SHADER_RESOURCE_VIEW_DESC desc{};
		depthIn.depth->GetDesc(&desc);
		msDepth = desc.ViewDimension == D3D11_SRV_DIMENSION_TEXTURE2DMS;
	}
	ParticleConstants constants{ depthIn.nearZ, depthIn.farZ, soft ? 1.0f : 0.0f, 0.0f };
	if (SUCCEEDED(context->Map(m_constants.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		memcpy(mapped.pData, &constants, sizeof(constants));
		context->Unmap(m_constants.Get(), 0);
	}

	ID3D11RenderTargetView* rtv = nullptr;
	ID3D11DepthStencilView* dsv = nullptr;
	if (soft)
	{
		context->OMGetRenderTargets(1, &rtv, &dsv);
		context->OMSetRenderTargets(1, &rtv, depthIn.readOnlyDepth);
	}

	UINT stride = sizeof(Vertex), offset = 0;
	float blendFactor[4] = { 0, 0, 0, 0 };
	context->IASetInputLayout(m_layout.Get());
	context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->VSSetShader(m_VS.Get(), nullptr, 0);
	context->PSSetShader(msDepth ? m_PSms.Get() : m_PS.Get(), nullptr, 0);
	context->PSSetConstantBuffers(SLOT_CB_PARTICLE, 1, m_constants.GetAddressOf());
	if (m_hasAtlas) m_atlasTexture.Bind(context, SLOT_TEX_PARTICLE);
	context->PSSetSamplers(SLOT_SAMP_PARTICLE, 1, m_atlasSampler.GetAddressOf()); // ours, not the texture's (wrap) one
	ID3D11ShaderResourceView* depthSrv = soft ? depthIn.depth : nullptr;
	context->PSSetShaderResources(SLOT_TEX_PARTICLE_DEPTH, 1, &depthSrv);
	context->OMSetBlendState(m_premultipliedBlend.Get(), blendFactor, 0xffffffff);
	context->OMSetDepthStencilState(m_depthReadOnly.Get(), 0);
	context->RSSetState(m_noCull.Get());

	context->Draw((UINT)m_vertices.size(), 0);

	// unbind the depth texture before anything writes depth again, then put the writable depth view back
	ID3D11ShaderResourceView* none = nullptr;
	context->PSSetShaderResources(SLOT_TEX_PARTICLE_DEPTH, 1, &none);
	if (soft)
	{
		context->OMSetRenderTargets(1, &rtv, dsv);
		if (rtv) rtv->Release();
		if (dsv) dsv->Release();
	}
	// Back to the defaults everything else expects (same as MeshRenderer does after its alpha path).
	context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
	context->OMSetDepthStencilState(nullptr, 0);
	context->RSSetState(nullptr);
}
