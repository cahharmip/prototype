#include "MainCamera.h"
#include "../../Engine/Core/InputManager.h"
#include "../../Engine/Library/imgui/imgui.h"
#include "../../Engine/Core/StaticCollisionMesh.h"
#include <algorithm>
#include <cmath>

namespace
{
	constexpr float kMinEyeGap = 0.05f;   // m: keeps the eye off the look point (LookAt needs a direction)
	constexpr int kKeepOnScreenSteps = 3; // the hard limit's re-solve on the shown eye: each step lands within a few 0.001
}

void MainCamera::Init(ID3D11Device* device)
{
	InputManager::Get().SetCursorLocked(true);
	// ORDER MATTERS: components update in the order they are added. CameraComponent::Update() rewrites m_at,
	// so it must run BEFORE the state machine, whose states call SetLookAt() through ApplyOrbit().
	m_camera = AddComponent<CameraComponent>();
	m_stateMachine = AddComponent<StateMachine<State>>();
	m_camera->m_pitch = 15.0f;
	m_baseFov = m_camera->GetFov();
	GameObject::Init(device);
	SetupStateMachine();
	m_stateMachine->Start(State::FreeCamera);
}

void MainCamera::Update(float deltatime)
{
	m_frameDt = deltatime;
	UpdateDodgeZoom(deltatime);
	UpdateShakeAndFov(deltatime);
	// the handheld drift belongs to the lock-on shot only (free look is the player's own hand; the authored shots stay still)
	const bool driftOn = m_tuning.loaded && m_enemy != nullptr && m_stateMachine->GetCurrentState() == State::LockOn;
	m_impulses.Update(deltatime, driftOn, m_tuning.drift);
	m_framing.Update(deltatime);
	m_lockRigRan = false;
	m_keepOnScreen = false; // only a lock-on frame that ran its composer asks for it
	GameObject::Update(deltatime); // CameraComponent, then the state machine (see Init)
}

bool MainCamera::LoadTuning(const std::string& path)
{
	// the rig is NOT restarted: new framing numbers are eased into by its springs, and a refused file changes nothing
	// (a restart re-centres the enemy at once, a visible snap mid-fight)
	m_tuningPath = path;
	return m_tuning.Load(path);
}

void MainCamera::Kick(const std::string& id)
{
	const CameraTuning::Kick* shape = m_tuning.FindKick(id);
	if (shape != nullptr) { m_impulses.Kick(*shape); return; }
	// the Director checked the name at load; only a camera.json reloaded without it (or refused) gets here
	Debug::Log(L"Camera: no kick \"" + Debug::ToWideString(id.c_str()) + L"\" in " + Debug::ToWideString(m_tuningPath.c_str()) + L": nothing played\n");
}

void MainCamera::Frame(const std::string& id, const GameObject* subject)
{
	const CameraTuning::FramingProfile* profile = m_tuning.FindFramingProfile(id);
	if (profile != nullptr) { m_framing.Play(*profile, subject); return; }
	// as Kick: the Director checked the name at load
	Debug::Log(L"Camera: no framing profile \"" + Debug::ToWideString(id.c_str()) + L"\" in " + Debug::ToWideString(m_tuningPath.c_str()) + L": nothing played\n");
}

void MainCamera::PlayCounterEvent(GameObject* attacker, GameObject* victim, float holdSeconds)
{
	m_counterProperties.shotA = attacker;
	m_counterProperties.shotB = victim;
	m_counterProperties.shotHoldSeconds = holdSeconds;
	m_counterProperties.shotTime = 0.0f;
}

void MainCamera::DrawTuningUI()
{
	ImGui::SliderFloat("Enter blend seconds", &m_enterBlendSeconds, 0.01f, 1.0f);
	ImGui::SeparatorText("Game pad");
	InputManager::Get().GetPad().DrawDebugUI();
	ImGui::SliderFloat("Pad look speed (deg/s)", &m_freeCameraProperties.padLookSpeed, 30.0f, 400.0f);
	ImGui::SliderFloat("Stick dead zone", &InputManager::Get().GetPadForTuning().m_deadZone, 0.0f, 0.5f);
	ImGui::SeparatorText("Follow damping (seconds, 0 = rigid)");
	ImGui::SliderFloat("Pivot ground", &m_followDamping.pivotSmoothXZ, 0.0f, 1.0f);
	ImGui::SliderFloat("Pivot height", &m_followDamping.pivotSmoothY, 0.0f, 1.0f);
	ImGui::SliderFloat("Free look angles", &m_followDamping.angleSmooth, 0.0f, 0.5f);
	ImGui::SliderFloat("Distance", &m_followDamping.distanceSmooth, 0.0f, 1.0f);
	ImGui::SeparatorText("Collision (spring arm)");
	ImGui::Checkbox("Arm collision", &m_collision.enabled);
	ImGui::SliderFloat("Probe radius", &m_collision.probeRadius, 0.18f, 0.6f); // below 0.18 the near plane's corners clip
	ImGui::SliderFloat("Chest height", &m_collision.anchorHeight, 0.3f, 2.0f);
	ImGui::SliderFloat("Grow back (s)", &m_collision.outSmooth, 0.0f, 1.5f);
	ImGui::Checkbox("Enemy body blocks (off: it fades)", &m_collision.enemyBlocks);
	ImGui::SliderFloat("Root jump reset (m)", &m_collision.rootJumpReset, 0.05f, 3.0f);
	ImGui::Text("arm cap %.2f m, probe %.3f ms (world: %s)", m_collision.cap > 1e8f ? -1.0f : m_collision.cap, m_collision.probeMs,
		m_collisionWorld != nullptr ? "arena" : "none");
	ImGui::SeparatorText("Occlusion fade (dither)");
	ImGui::SliderFloat("Gone at (m)", &m_fade.fadeNear, 0.0f, 1.0f);
	ImGui::SliderFloat("Solid from (m)", &m_fade.fadeFar, 0.05f, 2.0f);
	ImGui::SeparatorText("Lock-on composer + framing + impulses (camera.json)");
	if (ImGui::Button("Reload camera.json")) LoadTuning(m_tuningPath);
	if (!m_tuning.loaded)
	{
		ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.3f, 1.0f), "camera.json never loaded: lock-on is a plain follow camera (see the log)");
	}
	else
	{
		static const char* kZoneNames[] = { "dead", "soft", "fast", "hard limit" }; // LockOnRig::Zone order
		if (const LockOnRig::Readout* r = LockReadout())
			ImGui::Text("enemy at x %+.2f (%s), yaw %.1f (%+.1f off the axis%s), back %.2f up %.2f side %.2f", r->screenX, kZoneNames[(int)r->zone],
				r->yaw, r->axisDriftDeg, r->driftCapped ? ", capped" : "", r->shot.back, r->shot.up, r->shot.side);
		// sliders edit this run only (Reload drops them); each range keeps dead < soft <= hard
		CameraTuning::Composer& c = m_tuning.composer;
		ImGui::SliderFloat("Rest x", &c.centerX, -0.5f, 0.5f);
		ImGui::SliderFloat("Dead zone", &c.deadZone, 0.0f, c.softZone - 0.01f);
		ImGui::SliderFloat("Soft zone", &c.softZone, c.deadZone + 0.01f, c.hardLimit);
		ImGui::SliderFloat("Hard limit", &c.hardLimit, c.softZone, 0.98f - fabsf(c.centerX));
		ImGui::SliderFloat("Soft turn (deg/s)", &c.softTurnDegPerSec, 0.0f, 600.0f);
		ImGui::SliderFloat("Fast turn (deg/s)", &c.fastTurnDegPerSec, 0.0f, 1500.0f);
		ImGui::SliderFloat("Max turn off the enemy axis (deg)", &c.maxAxisDriftDeg, 0.0f, 180.0f);
		ImGui::SliderFloat("Enemy fits in (screen share)", &m_tuning.framing.enemyFitShare, 0.1f, 1.0f);
		ImGui::SliderFloat("Follow the player (s)", &m_tuning.springs.anchorSeconds, 0.0f, 1.0f);
		ImGui::SliderFloat("Framing change (s)", &m_tuning.springs.framingSeconds, 0.0f, 1.0f);
		ImGui::SliderFloat("Pitch follow (s)", &m_tuning.springs.pitchSeconds, 0.0f, 1.0f);
		ImGui::SliderFloat("Drift yaw (deg)", &m_tuning.drift.yawDeg, 0.0f, 5.0f);
		ImGui::SliderFloat("Drift pitch (deg)", &m_tuning.drift.pitchDeg, 0.0f, 5.0f);
		ImGui::SliderFloat("Drift speed (Hz)", &m_tuning.drift.frequencyHz, 0.01f, 5.0f);
		for (const CameraTuning::Kick& k : m_tuning.kicks)
		{
			if (ImGui::Button(("Test kick: " + k.name).c_str())) m_impulses.Kick(k);
		}
		ImGui::Text("framing profiles running: %d", m_framing.Running());
		for (const CameraTuning::FramingProfile& p : m_tuning.framingProfiles)
		{
			if (ImGui::Button(("Test framing: " + p.name).c_str())) m_framing.Play(p, m_enemy);
		}
	}
	ImGui::SeparatorText("Impact (beat 1)");
	ImGui::SliderFloat("Shake seconds", &m_counterProperties.shakeSeconds, 0.0f, 1.0f);
	ImGui::SliderFloat("Shake amplitude", &m_counterProperties.shakeAmplitude, 0.0f, 2.0f);
	ImGui::SliderFloat("Shake frequency", &m_counterProperties.shakeConfig.scale, 1.0f, 40.0f);
	ImGui::SliderInt("Shake octaves", &m_counterProperties.shakeConfig.octaves, 1, 6);
	ImGui::SliderFloat("Zoom seconds", &m_counterProperties.zoomSeconds, 0.0f, 1.0f);
	ImGui::SliderFloat("Zoom amount", &m_counterProperties.zoomAmount, 0.0f, 3.0f);
	ImGui::SliderFloat("Impact yaw", &m_counterProperties.impactYawDegrees, -45.0f, 45.0f);
	ImGui::SeparatorText("Counter shot (beats 2-3)");
	ImGui::SliderFloat("Yaw offset", &m_counterProperties.shotYawOffset, 0.0f, 180.0f);
	ImGui::SliderFloat("Pitch", &m_counterProperties.shotPitch, -30.0f, 30.0f);
	ImGui::SliderFloat("Distance", &m_counterProperties.shotDistance, 1.0f, 10.0f);
	ImGui::SliderFloat("Height", &m_counterProperties.shotHeight, 0.0f, 3.0f);
	ImGui::SliderFloat("Blend in", &m_counterProperties.shotBlendInSeconds, 0.01f, 1.0f);
	ImGui::SliderFloat("Blend out", &m_counterProperties.shotBlendOutSeconds, 0.01f, 1.5f);
	ImGui::SeparatorText("Hit kick (player's punches)");
	ImGui::SliderFloat("Kick frequency (Hz)", &m_kick.frequency, 1.0f, 20.0f);
	ImGui::SliderFloat("Kick damping", &m_kick.damping, 0.05f, 1.0f);
	if (ImGui::Button("Test kick left")) KickSideways(-1.0f, 0.08f);
	ImGui::SameLine();
	if (ImGui::Button("Test kick right")) KickSideways(1.0f, 0.08f);
	ImGui::SeparatorText("Perfect dodge zoom");
	ImGui::SliderFloat("Dodge zoom amount", &m_dodgeZoomProperties.zoomAmount, 0.0f, 3.0f);
	ImGui::SliderFloat("Dodge zoom in", &m_dodgeZoomProperties.inSeconds, 0.01f, 0.5f);
	ImGui::SliderFloat("Dodge zoom out", &m_dodgeZoomProperties.outSeconds, 0.01f, 1.0f);
	ImGui::SliderFloat("Dodge min distance", &m_dodgeZoomProperties.minDistance, 0.3f, 3.0f);
	if (ImGui::Button("Test dodge zoom")) PlayDodgeZoom(0.6f);
}

// ------------------------------------------------------------------------------------------------
// Orbit helpers
// ------------------------------------------------------------------------------------------------

void MainCamera::ApplyOrbit(const Orbit& stateOrbit, bool rootAtPlayer)
{
	Orbit orbit = stateOrbit;
	if (m_dodgeZoomProperties.weight > 0.0f)
	{
		float zoomed = orbit.distance - m_dodgeZoomProperties.zoomAmount * m_dodgeZoomProperties.weight;
		orbit.distance = (std::max)(zoomed, (std::min)(orbit.distance, m_dodgeZoomProperties.minDistance));
	}

	m_lastOrbit = orbit; // un-shaken: blends start from the framing, not from a shaken frame
	m_hasLastOrbit = true;
	// shake + kick: one offset added to the eye AND the look point at the end (same picture as moving the pivot),
	// so the collision works on the steady framing and the shake stays sharp
	DirectX::XMFLOAT3 offset = m_kick.offset;
	if (m_shake.time >= 0.0f)
	{
		float k = m_shake.time / m_shake.seconds;
		float envelope = k < m_shake.sustain ? 1.0f : 1.0f - (k - m_shake.sustain) / (std::max)(1.0f - m_shake.sustain, 0.001f);
		if (m_shake.rampIn > 0.0f) envelope *= (std::min)(1.0f, m_shake.time / m_shake.rampIn);
		float a = m_shake.amplitude * std::clamp(envelope, 0.0f, 1.0f);
		offset.x += m_shake.noise.octaveNoise(m_shake.time, m_shake.config) * a;
		offset.y += m_shake.noise.octaveNoise(m_shake.time + 1000.0f, m_shake.config) * a;
		offset.z += m_shake.noise.octaveNoise(m_shake.time + 2000.0f, m_shake.config) * a * 0.5f;
	}

	float yawRad = DirectX::XMConvertToRadians(orbit.yaw);
	float pitchRad = DirectX::XMConvertToRadians(orbit.pitch);

	// Same forward-vector convention as the old free-fly camera: this is the direction the camera LOOKS.
	// The camera itself sits behind the pivot along the opposite of that direction, at `distance`.
	DirectX::XMFLOAT3 forward{
		cosf(pitchRad) * sinf(yawRad),
		sinf(pitchRad),
		cosf(pitchRad) * cosf(yawRad)
	};

	DirectX::XMFLOAT3 eye{
		orbit.pivot.x - forward.x * orbit.distance,
		orbit.pivot.y - forward.y * orbit.distance,
		orbit.pivot.z - forward.z * orbit.distance
	};
	eye = ResolveCollision(eye, orbit.pivot, rootAtPlayer); // R11 spring arm
	// S9b E layer: named kicks + the handheld drift, on top like the shake (the arm above saw the steady framing)
	const float shownDistance = sqrtf((orbit.pivot.x - eye.x) * (orbit.pivot.x - eye.x) + (orbit.pivot.y - eye.y) * (orbit.pivot.y - eye.y) +
		(orbit.pivot.z - eye.z) * (orbit.pivot.z - eye.z)); // after the arm: a wall-shortened arm can't be punched through its look point
	const CameraImpulses::Offsets impulse = m_impulses.Evaluate(orbit.yaw, orbit.pitch, shownDistance, m_tuning.drift);
	offset = { offset.x + impulse.view.x, offset.y + impulse.view.y, offset.z + impulse.view.z };
	m_shownEye = { eye.x + offset.x + impulse.eye.x, eye.y + offset.y + impulse.eye.y, eye.z + offset.z + impulse.eye.z };
	transform->SetPosition(m_shownEye.x, m_shownEye.y, m_shownEye.z);
	DirectX::XMFLOAT3 look{ orbit.pivot.x + offset.x + impulse.look.x, orbit.pivot.y + offset.y + impulse.look.y, orbit.pivot.z + offset.z + impulse.look.z };
	// S9b fix 1: the composer's hard limit again, on the eye the arm, zoom and impulses really left (the enter blend
	// is the one exception: it swings in from a view that may face away, and its end frame is checked)
	if (m_keepOnScreen && m_enterBlendTime < 0.0f) look = KeepInsideHardLimit(m_shownEye, look, m_keepOnScreenPoint);
	// overrides the yaw/pitch-derived `m_at` that CameraComponent::Update() computed this frame
	m_camera->SetLookAt(look);
}

float MainCamera::TanHalfFovX() const
{
	return tanf(DirectX::XMConvertToRadians(m_camera->GetFov()) * 0.5f) * m_aspect;
}

DirectX::XMFLOAT3 MainCamera::KeepInsideHardLimit(const DirectX::XMFLOAT3& eye, DirectX::XMFLOAT3 look, const DirectX::XMFLOAT3& point) const
{
	using namespace DirectX;
	const CameraTuning::Composer& c = m_tuning.composer;
	const float tanHalfX = TanHalfFovX();
	// a few exact steps: measure the point's screen x through the same look-at as the view matrix, turn the look about
	// the eye (around world Y) by the angle that would put it on the limit, measure again (the turn is small: 3 settle it)
	for (int step = 0; step < kKeepOnScreenSteps; ++step)
	{
		const XMVECTOR e = XMLoadFloat3(&eye);
		const XMVECTOR back = XMVector3Normalize(XMVectorSubtract(e, XMLoadFloat3(&look))); // view +z (right-handed: looks along -z)
		const XMVECTOR right = XMVector3Normalize(XMVector3Cross(XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f), back));
		const XMVECTOR d = XMVectorSubtract(XMLoadFloat3(&point), e);
		const float ahead = -XMVectorGetX(XMVector3Dot(d, back));
		const float across = XMVectorGetX(XMVector3Dot(d, right));
		// beside or behind the eye: no screen x; treat it as far out on its side (the turn below brings it in)
		const float x = ahead > 1e-3f ? across / (ahead * tanHalfX) : (across >= 0.0f ? 1e3f : -1e3f);
		const float off = x - c.centerX;
		if (fabsf(off) <= c.hardLimit) break;
		const float edge = c.centerX + (off > 0.0f ? c.hardLimit : -c.hardLimit);
		// as LockOnRig: screen x = tan(yaw - bearing) / tanHalfX, so the yaw has to change by the difference of the two
		const float now = ahead > 1e-3f ? atanf(x * tanHalfX) : (across >= 0.0f ? XM_PIDIV2 : -XM_PIDIV2);
		const float turn = atanf(edge * tanHalfX) - now; // radians, + = yaw up (forward toward +X from +Z)
		const float vx = look.x - eye.x, vz = look.z - eye.z;
		look.x = eye.x + vx * cosf(turn) + vz * sinf(turn);
		look.z = eye.z - vx * sinf(turn) + vz * cosf(turn);
	}
	return look;
}

float MainCamera::ProbeArm(const DirectX::XMFLOAT3& root, const DirectX::XMFLOAT3& eye) const
{
	const DirectX::XMFLOAT3 d{ eye.x - root.x, eye.y - root.y, eye.z - root.z };
	const float length = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
	if (length < 1e-4f) return length;
	const float r = m_collision.probeRadius;
	float freeLength = length;

	if (m_collisionWorld != nullptr)
	{
		// sphere sweep approximated by a cone of 5 rays (中心 + 4 本): from the root to the eye and to 4 points
		// `r` around it. Starting all at the root means no ray starts inside a wall the player is touching.
		DirectX::XMFLOAT3 side{ d.z, 0.0f, -d.x };                 // horizontal, across the arm
		float sideLength = sqrtf(side.x * side.x + side.z * side.z);
		if (sideLength < 1e-4f) side = { 1.0f, 0.0f, 0.0f }; else { side.x /= sideLength; side.z /= sideLength; }
		DirectX::XMFLOAT3 up{ side.y * d.z - side.z * d.y, side.z * d.x - side.x * d.z, side.x * d.y - side.y * d.x }; // across, the other way
		const float upLength = sqrtf(up.x * up.x + up.y * up.y + up.z * up.z);
		up = { up.x / upLength, up.y / upLength, up.z / upLength };
		const DirectX::XMFLOAT3 offsets[5] = { { 0, 0, 0 }, { side.x * r, 0, side.z * r }, { -side.x * r, 0, -side.z * r },
			{ up.x * r, up.y * r, up.z * r }, { -up.x * r, -up.y * r, -up.z * r } };
		for (const DirectX::XMFLOAT3& o : offsets)
		{
			float f = 1.0f;
			if (m_collisionWorld->Raycast(root, { eye.x + o.x, eye.y + o.y, eye.z + o.z }, f))
				freeLength = (std::min)(freeLength, f * length - r); // the probe's centre stops r before the wall
		}
	}

	if (m_collision.enemyBlocks && m_enemy != nullptr)
	{
		// vertical cylinder grown by the probe radius: ray vs circle on the ground plane, then the height range
		const DirectX::XMFLOAT3 e = m_enemy->transform->GetPosition();
		const float R = m_collision.enemyRadius + r;
		const float px = root.x - e.x, pz = root.z - e.z;
		const float a = d.x * d.x + d.z * d.z, b = 2.0f * (px * d.x + pz * d.z), c = px * px + pz * pz - R * R;
		const float disc = b * b - 4.0f * a * c;
		if (c > 0.0f && a > 1e-6f && disc >= 0.0f) // c <= 0: the root is inside it: nothing better to do
		{
			const float t = (-b - sqrtf(disc)) / (2.0f * a);
			const float y = root.y + d.y * t;
			if (t >= 0.0f && t <= 1.0f && y >= e.y - r && y <= e.y + m_collision.enemyHeight + r)
				freeLength = (std::min)(freeLength, t * length);
		}
	}
	// review 6 N6: a hit wins (no minimum arm pushing the eye back into the wall); the body fades instead. The
	// small floor keeps the eye off the look point (a zero view direction asserts in LookAt).
	return std::clamp(freeLength, (std::min)(kMinEyeGap, length), length);
}

DirectX::XMFLOAT3 MainCamera::ResolveCollision(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& look, bool rootAtPlayer)
{
	CollisionProperties& c = m_collision;
	// authored shots (the intro) place the camera on purpose; with no player there is no arm
	if (!c.enabled || m_player == nullptr || m_cinematic.active)
	{
		c.cap = 1e9f;
		c.capVelocity = 0.0f;
		return eye;
	}
	LARGE_INTEGER t0, t1, freq;
	QueryPerformanceCounter(&t0);

	const DirectX::XMFLOAT3 p = m_player->transform->GetPosition();
	const DirectX::XMFLOAT3 chest{ p.x, p.y + c.anchorHeight, p.z };
	DirectX::XMFLOAT3 root = rootAtPlayer ? chest : look;
	if (!rootAtPlayer && m_collisionWorld != nullptr)
	{
		// the look point (the damped pivot trails the player) must not be on the far side of a wall from him
		const DirectX::XMFLOAT3 toLook{ look.x - chest.x, look.y - chest.y, look.z - chest.z };
		const float lookLength = sqrtf(toLook.x * toLook.x + toLook.y * toLook.y + toLook.z * toLook.z);
		float f = 1.0f;
		if (lookLength > 1e-4f && m_collisionWorld->Raycast(chest, look, f))
		{
			const float k = (std::max)(0.0f, f - c.probeRadius / lookLength);
			root = { chest.x + toLook.x * k, chest.y + toLook.y * k, chest.z + toLook.z * k };
		}
	}
	const DirectX::XMFLOAT3 d{ eye.x - root.x, eye.y - root.y, eye.z - root.z };
	const float length = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
	if (length < 1e-4f) return eye;

	c.lastFreeLength = ProbeArm(root, eye);
	const float jx = root.x - c.lastRoot.x, jy = root.y - c.lastRoot.y, jz = root.z - c.lastRoot.z;
	if (rootAtPlayer != c.lastRootAtPlayer || jx * jx + jy * jy + jz * jz > c.rootJumpReset * c.rootJumpReset)
	{
		// review 7 R1: the old cap was measured from another point (a counter starting from lock-on at a wall put
		// the eye between the fighters): start from this root's own free length
		c.cap = c.lastFreeLength;
		c.capVelocity = 0.0f;
	}
	c.lastRoot = root;
	c.lastRootAtPlayer = rootAtPlayer;
	if (c.lastFreeLength < c.cap) { c.cap = c.lastFreeLength; c.capVelocity = 0.0f; }               // fast in: at once
	else if (c.cap >= c.lastLength - 1e-3f) { c.cap = c.lastFreeLength; c.capVelocity = 0.0f; }     // the cap wasn't limiting: follow exactly
	else c.cap = SmoothDamp(c.cap, c.lastFreeLength, c.capVelocity, c.outSmooth, m_frameDt);        // slow out
	c.lastLength = length;
	const float k = (std::min)(length, c.cap) / length;

	QueryPerformanceCounter(&t1);
	QueryPerformanceFrequency(&freq);
	c.probeMs = (float)((t1.QuadPart - t0.QuadPart) * 1000.0 / (double)freq.QuadPart);
	return { root.x + d.x * k, root.y + d.y * k, root.z + d.z * k };
}

float MainCamera::OcclusionFade(const DirectX::XMFLOAT3& feet, float radius, float height) const
{
	// distance from the eye to the body (a vertical capsule-ish cylinder), minus its radius
	const float y = std::clamp(m_shownEye.y, feet.y, feet.y + height);
	const float dx = m_shownEye.x - feet.x, dy = m_shownEye.y - y, dz = m_shownEye.z - feet.z;
	const float gap = sqrtf(dx * dx + dy * dy + dz * dz) - radius;
	const float span = (std::max)(m_fade.fadeFar - m_fade.fadeNear, 1e-3f);
	return std::clamp((gap - m_fade.fadeNear) / span, 0.0f, 1.0f);
}

void MainCamera::BeginEnterBlend()
{
	if (!m_hasLastOrbit) { m_enterBlendTime = -1.0f; return; } // very first state: nothing on screen to blend from
	m_enterFrom = m_lastOrbit;
	m_enterBlendTime = 0.0f;
	m_activeEnterBlendSeconds = m_nextEnterBlendSeconds > 0.0f ? m_nextEnterBlendSeconds : m_enterBlendSeconds;
	m_nextEnterBlendSeconds = -1.0f;
}

void MainCamera::ApplyWithEnterBlend(const Orbit& target, float deltaTime, bool rootAtPlayer)
{
	if (m_enterBlendTime < 0.0f) { ApplyOrbit(target, rootAtPlayer); return; }

	m_enterBlendTime += deltaTime;
	float t = std::clamp(m_enterBlendTime / m_activeEnterBlendSeconds, 0.0f, 1.0f);
	if (t >= 1.0f) m_enterBlendTime = -1.0f;
	t = t * t * (3.0f - 2.0f * t); // smoothstep: eases out of the old framing and into the new one
	ApplyOrbit(LerpOrbit(m_enterFrom, target, t), rootAtPlayer); // blends pivot + angles + distance, so the camera swings around the arc instead of cutting through the player
}

float MainCamera::ShortestAngle(float fromDeg, float toDeg)
{
	// fmodf keeps the sign, so the result is in (-360, 360); fold it into [-180, 180].
	// (The old "+ 540" trick breaks once the free-camera yaw has wound past 1.5 turns.)
	float diff = fmodf(toDeg - fromDeg, 360.0f);
	if (diff > 180.0f)  diff -= 360.0f;
	if (diff < -180.0f) diff += 360.0f;
	return diff;
}

MainCamera::Orbit MainCamera::LerpOrbit(const Orbit& from, const Orbit& to, float t)
{
	Orbit result;
	result.pivot.x = from.pivot.x + (to.pivot.x - from.pivot.x) * t;
	result.pivot.y = from.pivot.y + (to.pivot.y - from.pivot.y) * t;
	result.pivot.z = from.pivot.z + (to.pivot.z - from.pivot.z) * t;
	result.yaw = from.yaw + ShortestAngle(from.yaw, to.yaw) * t; // shortest way around
	result.pitch = from.pitch + (to.pitch - from.pitch) * t;
	result.distance = from.distance + (to.distance - from.distance) * t;
	return result;
}

float MainCamera::SmoothDamp(float current, float target, float& velocity, float smoothTime, float deltaTime)
{
	if (smoothTime <= 0.0f) { velocity = 0.0f; return target; }
	// critically damped spring solved per step (GPG4 1.10): the polynomial approximates e^(-omega dt), so it stays
	// stable at any frame time. The camera gets REAL time (DemoScene), so it keeps settling through hit-stop and
	// slow motion: the framing never freezes half-way
	const float omega = 2.0f / smoothTime;
	const float x = omega * deltaTime;
	const float decay = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
	const float change = current - target;
	const float temp = (velocity + omega * change) * deltaTime;
	velocity = (velocity - omega * temp) * decay;
	float result = target + (change + temp) * decay;
	if ((target - current > 0.0f) == (result > target)) { result = target; velocity = 0.0f; } // never past the target (pitch limits hold)
	return result;
}

void MainCamera::DampPoint(DirectX::XMFLOAT3& current, const DirectX::XMFLOAT3& target, DirectX::XMFLOAT3& velocity, float smoothTime, float deltaTime)
{
	current.x = SmoothDamp(current.x, target.x, velocity.x, smoothTime, deltaTime);
	current.y = SmoothDamp(current.y, target.y, velocity.y, smoothTime, deltaTime);
	current.z = SmoothDamp(current.z, target.z, velocity.z, smoothTime, deltaTime);
}

MainCamera::Orbit MainCamera::DampOrbit(const Orbit& target, float angleSmooth, float deltaTime)
{
	OrbitDamper& d = m_damper;
	if (!d.valid)
	{
		d.shown = target;
		d.velocity = Orbit{};
		d.velocity.distance = 0.0f;
		d.valid = true;
		return target;
	}
	const FollowDampingProperties& p = m_followDamping;
	d.shown.pivot.x = SmoothDamp(d.shown.pivot.x, target.pivot.x, d.velocity.pivot.x, p.pivotSmoothXZ, deltaTime);
	d.shown.pivot.z = SmoothDamp(d.shown.pivot.z, target.pivot.z, d.velocity.pivot.z, p.pivotSmoothXZ, deltaTime);
	d.shown.pivot.y = SmoothDamp(d.shown.pivot.y, target.pivot.y, d.velocity.pivot.y, p.pivotSmoothY, deltaTime);
	const float yawTarget = d.shown.yaw + ShortestAngle(d.shown.yaw, target.yaw); // never the long way round
	d.shown.yaw = SmoothDamp(d.shown.yaw, yawTarget, d.velocity.yaw, angleSmooth, deltaTime);
	d.shown.pitch = SmoothDamp(d.shown.pitch, target.pitch, d.velocity.pitch, angleSmooth, deltaTime);
	d.shown.distance = SmoothDamp(d.shown.distance, target.distance, d.velocity.distance, p.distanceSmooth, deltaTime);
	return d.shown;
}

MainCamera::Orbit MainCamera::OrbitFromLook(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& look)
{
	// ApplyOrbit puts the camera at pivot - forward * distance. With pivot = look and forward = (look - eye) / length,
	// that lands exactly on `eye` again.
	float dx = look.x - eye.x;
	float dy = look.y - eye.y;
	float dz = look.z - eye.z;
	float length = sqrtf(dx * dx + dy * dy + dz * dz);

	Orbit result;
	result.pivot = look;
	result.distance = length;
	if (length < 0.0001f) return result; // eye on the target: there is no direction, keep yaw/pitch 0

	result.yaw = DirectX::XMConvertToDegrees(atan2f(dx, dz));                                 // same as ApplyOrbit: 0 = +Z
	result.pitch = DirectX::XMConvertToDegrees(asinf(std::clamp(dy / length, -1.0f, 1.0f))); // + = looking up
	return result;
}

// ------------------------------------------------------------------------------------------------
// States
// ------------------------------------------------------------------------------------------------

void MainCamera::SetupStateMachine()
{
	StateNode<State> freeCamera(L"FreeCamera");
	freeCamera.AddTransition(State::LockOn, [this] { return IsLockedOn(); });
	freeCamera.SetOnEnter([this] { BeginEnterBlend(); m_damper.valid = false; });
	freeCamera.SetOnUpdate([this](float deltaTime)
		{
			if (m_player == nullptr) return; // SetTargets() not called yet

			InputManager& input = InputManager::Get();
			m_camera->m_yaw += -input.GetMouseDeltaX() * m_freeCameraProperties.lookSpeed;
			m_camera->m_pitch += -input.GetMouseDeltaY() * m_freeCameraProperties.lookSpeed;
			// pad: right stick, same directions as the mouse (stick right = look right, up = look up)
			DirectX::XMFLOAT2 look = input.GetPad().GetRightStick();
			m_camera->m_yaw += -look.x * m_freeCameraProperties.padLookSpeed * deltaTime;
			m_camera->m_pitch += look.y * m_freeCameraProperties.padLookSpeed * deltaTime;

			if (m_camera->m_pitch > m_freeCameraProperties.maxPitch) { m_camera->m_pitch = m_freeCameraProperties.maxPitch; }
			if (m_camera->m_pitch < m_freeCameraProperties.minPitch) { m_camera->m_pitch = m_freeCameraProperties.minPitch; }

			DirectX::XMFLOAT3 playerPos = m_player->transform->GetPosition();
			Orbit target;
			target.pivot = { playerPos.x, playerPos.y + m_freeCameraProperties.pivotHeight, playerPos.z };
			target.yaw = m_camera->m_yaw;
			target.pitch = m_camera->m_pitch;
			target.distance = m_freeCameraProperties.orbitDistance;
			// the input (m_yaw / m_pitch) and the player's move direction stay exact; only what is SHOWN is damped
			Orbit shown = DampOrbit(target, m_followDamping.angleSmooth, deltaTime);
			shown.pitch = std::clamp(shown.pitch, m_freeCameraProperties.minPitch, m_freeCameraProperties.maxPitch); // a reversing target can't push it past
			m_damper.shown.pitch = shown.pitch;
			ApplyWithEnterBlend(shown, deltaTime);
		}
	);

	StateNode<State> lockOn(L"LockOn");
	lockOn.AddTransition(State::FreeCamera, [this] { return !IsLockedOn(); });
	lockOn.SetOnEnter([this] { BeginEnterBlend(); m_damper.valid = false; m_lockFollow.valid = false; });
	lockOn.SetOnUpdate([this](float deltaTime)
		{
			if (m_player == nullptr) return;

			DirectX::XMFLOAT3 playerPos = m_player->transform->GetPosition();

			// no enemy, or camera.json never loaded (S9b fix 1: no second lock-on camera): the free camera's follow
			// framing; with an enemy its yaw is the player -> enemy axis, so W still walks straight at it
			if (m_enemy == nullptr || !m_tuning.loaded)
			{
				if (m_enemy != nullptr)
				{
					const DirectX::XMFLOAT3 e = m_enemy->transform->GetPosition();
					m_camera->m_yaw = DirectX::XMConvertToDegrees(atan2f(e.x - playerPos.x, e.z - playerPos.z));
				}
				Orbit target;
				target.pivot = { playerPos.x, playerPos.y + m_freeCameraProperties.pivotHeight, playerPos.z };
				target.yaw = m_camera->m_yaw;
				target.pitch = m_camera->m_pitch;
				target.distance = m_freeCameraProperties.orbitDistance;
				m_lockFollow.valid = false; // the enemy comes back: the rig starts from the screen, not an old framing
				ApplyWithEnterBlend(DampOrbit(target, m_followDamping.angleSmooth, deltaTime), deltaTime);
				return;
			}

			const DirectX::XMFLOAT3 enemyPos = m_enemy->transform->GetPosition();
			m_damper.valid = false; // the free damper restarts from the screen if lock-on loses its enemy
			UpdateLockComposed(playerPos, enemyPos, DirectX::XMConvertToDegrees(atan2f(enemyPos.x - playerPos.x, enemyPos.z - playerPos.z)), deltaTime);
		}
	);

	StateNode<State> counter(L"Counter");
	counter.AddTransition(State::LockOn, [this] { return m_counterProperties.impactTime < 0.0f && m_counterProperties.shotTime < 0.0f && IsLockedOn(); });
	counter.AddTransition(State::FreeCamera, [this] { return m_counterProperties.impactTime < 0.0f && m_counterProperties.shotTime < 0.0f && !IsLockedOn(); });
	counter.SetOnEnter([this] { m_counterProperties.base = m_lastOrbit; });
	counter.SetOnUpdate([this](float deltaTime)
		{
			CounterProperties& cProperties = m_counterProperties;

			// 1. Start fresh from the base every frame. Nothing below writes back into base or m_camera->m_yaw,
			//    so the blends can't pile up frame after frame, and when w returns to 0 we are back where we started.
			Orbit shown = cProperties.base;

			// 2. Beats 2-3: blend from the base toward the side shot.
			if (cProperties.shotTime >= 0.0f && cProperties.shotA != nullptr && cProperties.shotB != nullptr)
			{
				cProperties.shotTime += deltaTime;
				float w; // 0 = normal framing, 1 = full counter shot
				if (cProperties.shotTime < cProperties.shotBlendInSeconds)                                 w = cProperties.shotTime / cProperties.shotBlendInSeconds;
				else if (cProperties.shotTime < cProperties.shotHoldSeconds)                               w = 1.0f;
				else if (cProperties.shotTime < cProperties.shotHoldSeconds + cProperties.shotBlendOutSeconds)       w = 1.0f - (cProperties.shotTime - cProperties.shotHoldSeconds) / cProperties.shotBlendOutSeconds;
				else { w = 0.0f; cProperties.shotTime = -1.0f; }

				DirectX::XMFLOAT3 a = cProperties.shotA->transform->GetPosition();
				DirectX::XMFLOAT3 b = cProperties.shotB->transform->GetPosition();
				Orbit shot;
				shot.pivot = { (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f + cProperties.shotHeight, (a.z + b.z) * 0.5f };
				shot.yaw = DirectX::XMConvertToDegrees(atan2f(b.x - a.x, b.z - a.z)) + cProperties.shotYawOffset;
				shot.pitch = cProperties.shotPitch;
				shot.distance = cProperties.shotDistance;

				shown = LerpOrbit(cProperties.base, shot, w);
			}

			// 3. Beat 1: impact layer ON TOP of the shot (zoom, yaw nudge, shake).
			if (cProperties.impactTime >= 0.0f)
			{
				cProperties.impactTime += deltaTime;
				if (cProperties.impactTime < cProperties.zoomSeconds)
				{
					float bump = sinf(cProperties.impactTime / cProperties.zoomSeconds * DirectX::XM_PI); // 0 -> peak -> 0: nothing jumps when it ends
					shown.distance -= cProperties.zoomAmount * bump;
					shown.yaw += cProperties.impactYawDegrees * bump;
				}
				if (cProperties.impactTime < cProperties.shakeSeconds)
				{
					float falloff = 1.0f - cProperties.impactTime / cProperties.shakeSeconds; // its OWN duration, so it fades to exactly 0
					shown.pivot.x += cProperties.shakeNoise.octaveNoise(cProperties.impactTime, cProperties.shakeConfig) * cProperties.shakeAmplitude * falloff;
					shown.pivot.y += cProperties.shakeNoise.octaveNoise(cProperties.impactTime + 1000.0f, cProperties.shakeConfig) * cProperties.shakeAmplitude * falloff;
				}
				if (cProperties.impactTime >= (std::max)(cProperties.zoomSeconds, cProperties.shakeSeconds)) cProperties.impactTime = -1.0f;
			}

			// 4. The screen gets ONLY the layered result.
			ApplyOrbit(shown);
		}
	);

	StateNode<State> eventFocus(L"EventFocus");
	eventFocus.SetOnEnter([this]
		{
			// Start from what is on screen NOW (after a killing-blow counter has finished), not from FocusOn() time.
			m_eventFocusProperties.base = m_lastOrbit;
			m_eventFocusProperties.focusTime = 0.0f;
		});
	eventFocus.SetOnUpdate([this](float deltaTime)
		{
			EventFocusProperties& f = m_eventFocusProperties;
			if (f.focusTarget == nullptr) return;

			f.focusTime += deltaTime;
			float t = std::clamp(f.focusTime / f.focusBlendSeconds, 0.0f, 1.0f);
			float blend = t * t * (3.0f - 2.0f * t);

			DirectX::XMFLOAT3 targetPos = f.focusTarget->transform->GetPosition();
			Orbit shown;
			shown.pivot.x = f.base.pivot.x + (targetPos.x - f.base.pivot.x) * blend;
			shown.pivot.y = f.base.pivot.y + (targetPos.y + f.focusHeight - f.base.pivot.y) * blend;
			shown.pivot.z = f.base.pivot.z + (targetPos.z - f.base.pivot.z) * blend;
			shown.yaw = f.base.yaw + f.focusOrbitDegPerSec * f.focusTime;
			shown.pitch = f.base.pitch + (f.focusPitch - f.base.pitch) * blend;
			shown.distance = f.base.distance + (f.orbitDistance - f.base.distance) * blend;

			m_camera->m_yaw = shown.yaw; // keep the player's move direction matching the screen
			m_camera->m_pitch = shown.pitch;
			ApplyOrbit(shown);
		}
	);

	StateNode<State> cinematic(L"Cinematic");
	cinematic.AddTransition(State::LockOn, [this] { return !m_cinematic.active && IsLockedOn(); });
	cinematic.AddTransition(State::FreeCamera, [this] { return !m_cinematic.active && !IsLockedOn(); });
	cinematic.SetOnUpdate([this](float deltaTime)
		{
			CinematicProperties& c = m_cinematic;
			DirectX::XMFLOAT3 look = c.lookTarget != nullptr ? c.lookTarget->transform->GetPosition() : DirectX::XMFLOAT3{};
			look.y += c.lookHeight;
			Orbit target = OrbitFromLook(c.eye, look);
			if (!c.hasFrom) { c.from = target; c.hasFrom = true; } // nothing on screen yet: cut
			c.time += deltaTime;
			float t = c.blendSeconds > 0.0f ? std::clamp(c.time / c.blendSeconds, 0.0f, 1.0f) : 1.0f;
			t = t * t * (3.0f - 2.0f * t);
			ApplyOrbit(LerpOrbit(c.from, target, t));
		}
	);

	m_stateMachine->AddState(State::FreeCamera, freeCamera);
	m_stateMachine->AddState(State::Cinematic, cinematic);
	m_stateMachine->AddState(State::LockOn, lockOn);
	m_stateMachine->AddState(State::Counter, counter);
	m_stateMachine->AddState(State::EventFocus, eventFocus);

	m_stateMachine->AddAnyTransition(State::Counter, [this] { return m_counterProperties.impactTime >= 0.0f; });
	// the victory focus waits for the counter to finish (both wanted at once flickered between them every frame)
	m_stateMachine->AddAnyTransition(State::EventFocus, [this] { return m_eventFocusProperties.focusTarget != nullptr
		&& m_counterProperties.impactTime < 0.0f && m_counterProperties.shotTime < 0.0f; });
	m_stateMachine->AddAnyTransition(State::Cinematic, [this] { return m_cinematic.active && m_stateMachine->GetCurrentState() != State::Cinematic; });
}

void MainCamera::UpdateLockComposed(const DirectX::XMFLOAT3& playerPos, const DirectX::XMFLOAT3& enemyPos, float axisYawDeg, float deltaTime)
{
	const float gapX = enemyPos.x - playerPos.x, gapZ = enemyPos.z - playerPos.z;
	const float gap = sqrtf(gapX * gapX + gapZ * gapZ);
	// the zones are on the screen as it is NOW (a roar's narrower FOV included), so the hard limit holds on it (fix 1)
	const float tanHalfFovX = TanHalfFovX();

	// 1. B two-target framing: the gap and the enemy's size choose back / up / side / the look height. The fit uses
	//    the base FOV: a roar's FOV blend must not pull the camera back
	LockOnRig::Shot shot = LockOnRig::Frame(m_tuning.framing, gap, m_collision.enemyHeight, m_baseFov);
	// the reaction layer (the Director's camera.Frame profiles) on top of B, before the springs: the springs ease it
	// in and out like any gap change, and the composer below solves its yaw for the moved framing
	const FramingLayer::Offsets react = m_framing.Evaluate();
	shot.back = (std::max)(shot.back + react.back, CameraTuning::kMinBack);
	shot.up = (std::max)(shot.up + react.up, CameraTuning::kMinUp);
	shot.lookHeight += react.lookUp;

	// 2. springs (camera.json lockOn.springs): the player point the rig orbits, the framing values (a gap change
	//    eases, never snaps)
	LockFollow& f = m_lockFollow;
	const CameraTuning::Springs& damp = m_tuning.springs;
	const bool start = !f.valid;
	if (start)
	{
		f.anchor = playerPos;
		f.shot = shot;
		f.anchorVelocity = {};
		f.shotVelocity = LockOnRig::Shot{};
		f.pitchVelocity = 0.0f;
	}
	else
	{
		DampPoint(f.anchor, playerPos, f.anchorVelocity, damp.anchorSeconds, deltaTime);
		f.shot.back = SmoothDamp(f.shot.back, shot.back, f.shotVelocity.back, damp.framingSeconds, deltaTime);
		f.shot.up = SmoothDamp(f.shot.up, shot.up, f.shotVelocity.up, damp.framingSeconds, deltaTime);
		f.shot.side = SmoothDamp(f.shot.side, shot.side, f.shotVelocity.side, damp.framingSeconds, deltaTime);
		f.shot.lookHeight = SmoothDamp(f.shot.lookHeight, shot.lookHeight, f.shotVelocity.lookHeight, damp.framingSeconds, deltaTime);
	}

	// 3. A composer: the yaw turns only when the enemy leaves the dead zone. It reads the damped rig and the enemy's
	//    real position (a damped enemy point would lag a run-in); ApplyOrbit checks the hard limit once more on the eye
	//    the spring arm leaves
	const DirectX::XMFLOAT3 enemyLook{ enemyPos.x, enemyPos.y + f.shot.lookHeight, enemyPos.z };
	// a leaning profile moves the point the shot composes on toward the enemy's open attack box (the limb that strikes)
	DirectX::XMFLOAT3 leanTarget{}, limb{};
	if (react.limbShare > 0.0f && m_framing.LimbPoint(limb))
		leanTarget = { (limb.x - enemyLook.x) * react.limbShare, (limb.y - enemyLook.y) * react.limbShare, (limb.z - enemyLook.z) * react.limbShare };
	if (start) { f.lean = leanTarget; f.leanVelocity = {}; }
	else DampPoint(f.lean, leanTarget, f.leanVelocity, damp.framingSeconds, deltaTime);
	const DirectX::XMFLOAT3 look{ enemyLook.x + f.lean.x, enemyLook.y + f.lean.y, enemyLook.z + f.lean.z };
	if (start) m_lockRig.Start(m_tuning.composer, f.anchor, f.shot, look, tanHalfFovX, axisYawDeg);
	const float yaw = start ? m_lockRig.Last().yaw : m_lockRig.Compose(m_tuning.composer, f.anchor, f.shot, look, tanHalfFovX, axisYawDeg, deltaTime);
	m_lockRigRan = true;

	// the pitch aims at the framing's height on the enemy (B), on the look spring
	const DirectX::XMFLOAT3 eye = LockOnRig::EyeFor(f.anchor, yaw, f.shot);
	const float dx = look.x - eye.x, dy = look.y - eye.y, dz = look.z - eye.z;
	const float flat = sqrtf(dx * dx + dz * dz);
	const float pitchTarget = DirectX::XMConvertToDegrees(atan2f(dy, flat));
	f.pitch = start ? pitchTarget : SmoothDamp(f.pitch, pitchTarget, f.pitchVelocity, damp.pitchSeconds, deltaTime);
	f.valid = true;

	// the framing as an Orbit around a pivot as far away as the enemy: the enter blend, the dodge zoom and the counter
	// shot treat it like any other state's
	Orbit target;
	target.yaw = yaw;
	target.pitch = f.pitch;
	target.distance = (std::max)(sqrtf(flat * flat + dy * dy), kMinEyeGap);
	const float y = DirectX::XMConvertToRadians(yaw), p = DirectX::XMConvertToRadians(f.pitch);
	target.pivot = { eye.x + cosf(p) * sinf(y) * target.distance, eye.y + sinf(p) * target.distance, eye.z + cosf(p) * cosf(y) * target.distance };

	// the move basis is NOT the look: m_yaw (Player::ReadInput's camera forward) stays on the player -> enemy axis, so W
	// walks straight at the enemy and A/D circle it however far the composed yaw drifts
	m_camera->m_yaw = axisYawDeg;
	m_camera->m_pitch = target.pitch;
	m_keepOnScreen = true;
	m_keepOnScreenPoint = enemyLook; // the hard limit keeps the enemy itself on screen, however far the shot leans
	ApplyWithEnterBlend(target, deltaTime, true); // root = the chest: the look point is the enemy
}

void MainCamera::UpdateDodgeZoom(float deltaTime)
{
	DodgeZoomProperties& z = m_dodgeZoomProperties;
	if (z.time < 0.0f) { z.weight = 0.0f; return; }

	z.time += deltaTime;
	float w; // same in / hold / out shape as the counter shot
	if (z.time < z.inSeconds)                       w = z.time / z.inSeconds;
	else if (z.time < z.holdSeconds)                w = 1.0f;
	else if (z.time < z.holdSeconds + z.outSeconds) w = 1.0f - (z.time - z.holdSeconds) / z.outSeconds;
	else { w = 0.0f; z.time = -1.0f; }

	z.weight = w * w * (3.0f - 2.0f * w); // smoothstep: no sudden start or stop

}

void MainCamera::SetCinematicShot(DirectX::XMFLOAT3 eye, GameObject* lookTarget, float lookHeight, float blendSeconds)
{
	m_cinematic.eye = eye;
	m_cinematic.lookTarget = lookTarget;
	m_cinematic.lookHeight = lookHeight;
	m_cinematic.from = m_lastOrbit;
	m_cinematic.hasFrom = m_hasLastOrbit;
	m_cinematic.time = 0.0f;
	m_cinematic.blendSeconds = blendSeconds;
}

void MainCamera::EndCinematic(float blendSeconds, float freeYawDeg)
{
	m_cinematic.active = false;
	m_nextEnterBlendSeconds = blendSeconds;
	m_camera->m_yaw = freeYawDeg; // the free camera's orbit (and the player's move directions) start from here
}

void MainCamera::Shake(float seconds, float amplitude, float sustain, float rampIn)
{
	m_shake.rampIn = rampIn;
	m_shake.time = 0.0f;
	m_shake.seconds = (std::max)(seconds, 0.01f);
	m_shake.amplitude = amplitude;
	m_shake.sustain = std::clamp(sustain, 0.0f, 1.0f);
}

void MainCamera::KickSideways(float side, float peak)
{
	if (side == 0.0f || peak <= 0.0f) return;
	// the screen's right in the world = the camera's right: (-cos yaw, 0, sin yaw), as in Player::ReadInput
	float yawRad = DirectX::XMConvertToRadians(m_lastOrbit.yaw);
	DirectX::XMFLOAT3 right{ -cosf(yawRad), 0.0f, sinf(yawRad) };
	// a damped spring started at rest with speed v first swings out to (v / w) * e^(-z / s * atan(s / z)),
	// w = 2 pi f, z = damping, s = sqrt(1 - z^2): pick v so that swing is `peak` metres
	float omega = 2.0f * DirectX::XM_PI * m_kick.frequency;
	float z = std::clamp(m_kick.damping, 0.01f, 0.99f);
	float s = sqrtf(1.0f - z * z);
	float firstSwing = expf(-z / s * atanf(s / z));
	float v = side * peak * omega / firstSwing;
	m_kick.velocity.x += right.x * v;
	m_kick.velocity.z += right.z * v;
}

void MainCamera::BlendFov(float degrees, float seconds)
{
	m_fov.from = m_camera->GetFov();
	m_fov.to = degrees;
	m_fov.seconds = seconds;
	m_fov.time = 0.0f;
	if (seconds <= 0.0f) { m_camera->SetFov(degrees); m_fov.time = -1.0f; }
}

void MainCamera::UpdateShakeAndFov(float deltaTime)
{
	// kick spring: a = -omega^2 x - 2 damping omega v, in small steps (<= 1/240 s) so it stays stable. Real time: it plays
	// through the hit stop.
	{
		float omega = 2.0f * DirectX::XM_PI * m_kick.frequency;
		const int steps = (std::max)(4, (int)std::ceil(deltaTime * 240.0f)); // a long frame (loading hitch) gets more steps, so it can't blow up
		float h = deltaTime / steps;
		float* x[3] = { &m_kick.offset.x, &m_kick.offset.y, &m_kick.offset.z };
		float* v[3] = { &m_kick.velocity.x, &m_kick.velocity.y, &m_kick.velocity.z };
		for (int s = 0; s < steps; ++s)
			for (int i = 0; i < 3; ++i)
			{
				*v[i] += (-omega * omega * *x[i] - 2.0f * m_kick.damping * omega * *v[i]) * h;
				*x[i] += *v[i] * h;
			}
	}
	if (m_shake.time >= 0.0f)
	{
		m_shake.time += deltaTime;
		if (m_shake.time >= m_shake.seconds) m_shake.time = -1.0f;
	}
	if (m_fov.time >= 0.0f)
	{
		m_fov.time += deltaTime;
		float t = std::clamp(m_fov.time / m_fov.seconds, 0.0f, 1.0f);
		t = t * t * (3.0f - 2.0f * t);
		m_camera->SetFov(m_fov.from + (m_fov.to - m_fov.from) * t);
		if (m_fov.time >= m_fov.seconds) m_fov.time = -1.0f;
	}
}

void MainCamera::FocusOn(GameObject* target)
{
	m_eventFocusProperties.focusTarget = target; // start angles are taken in the EventFocus OnEnter
}
