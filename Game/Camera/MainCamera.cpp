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
	ApplyStartView(); // the defaults until camera.json is loaded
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
	const bool isFirstLoad = !m_tuning.loaded;
	if (!m_tuning.Load(path)) return false;
	// only where the game starts: a reload mid-fight never turns the camera the player is holding
	if (isFirstLoad) ApplyStartView();
	return true;
}

void MainCamera::ApplyStartView()
{
	m_camera->m_pitch = m_tuning.view.startPitchDeg;
	m_camera->SetFov(m_tuning.view.fovDeg);
	m_baseFov = m_tuning.view.fovDeg;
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
	ImGui::TextDisabled("sliders edit this run only: camera.json holds the numbers (Reload drops the changes)");
	CameraTuning& tuning = m_tuning;
	ImGui::SliderFloat("Enter blend seconds", &tuning.view.enterBlendSeconds, 0.01f, 1.0f);
	ImGui::SeparatorText("Game pad");
	InputManager::Get().GetPad().DrawDebugUI();
	ImGui::SliderFloat("Pad look speed (deg/s)", &tuning.freeOrbit.padDegPerSec, 30.0f, 400.0f);
	ImGui::SliderFloat("Stick dead zone", &InputManager::Get().GetPadForTuning().m_deadZone, 0.0f, 0.5f);
	ImGui::SeparatorText("Follow damping (seconds, 0 = rigid)");
	ImGui::SliderFloat("Pivot ground", &tuning.followDamping.pivotGroundSeconds, 0.0f, 1.0f);
	ImGui::SliderFloat("Pivot height", &tuning.followDamping.pivotHeightSeconds, 0.0f, 1.0f);
	ImGui::SliderFloat("Free look angles", &tuning.followDamping.angleSeconds, 0.0f, 0.5f);
	ImGui::SliderFloat("Distance", &tuning.followDamping.distanceSeconds, 0.0f, 1.0f);
	ImGui::SeparatorText("Collision (spring arm)");
	ImGui::Checkbox("Arm collision", &tuning.collision.enabled);
	ImGui::SliderFloat("Probe radius", &tuning.collision.probeRadius, 0.18f, 0.6f); // below 0.18 the near plane's corners clip
	ImGui::SliderFloat("Chest height", &tuning.collision.chestHeight, 0.3f, 2.0f);
	ImGui::SliderFloat("Grow back (s)", &tuning.collision.growBackSeconds, 0.0f, 1.5f);
	ImGui::Checkbox("Enemy body blocks (off: it fades)", &tuning.collision.enemyBlocks);
	ImGui::SliderFloat("Root jump reset (m)", &tuning.collision.rootJumpReset, 0.05f, 3.0f);
	ImGui::Text("arm cap %.2f m, probe %.3f ms (world: %s)", m_collision.cap > 1e8f ? -1.0f : m_collision.cap, m_collision.probeMs,
		m_collisionWorld != nullptr ? "arena" : "none");
	ImGui::SeparatorText("Occlusion fade (dither)");
	ImGui::SliderFloat("Gone at (m)", &tuning.occlusionFade.goneAt, 0.0f, 1.0f);
	ImGui::SliderFloat("Solid from (m)", &tuning.occlusionFade.solidFrom, 0.05f, 2.0f);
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
		// each range keeps dead < soft <= hard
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
	ImGui::SliderFloat("Shake seconds", &tuning.counterImpact.shakeSeconds, 0.0f, 1.0f);
	ImGui::SliderFloat("Shake amplitude", &tuning.counterImpact.shakeAmplitude, 0.0f, 2.0f);
	ImGui::SliderFloat("Shake frequency", &tuning.counterImpact.shakeFrequency, 1.0f, 40.0f);
	ImGui::SliderInt("Shake octaves", &tuning.counterImpact.shakeOctaves, 1, 6);
	ImGui::SliderFloat("Zoom seconds", &tuning.counterImpact.zoomSeconds, 0.0f, 1.0f);
	ImGui::SliderFloat("Zoom amount", &tuning.counterImpact.zoomAmount, 0.0f, 3.0f);
	ImGui::SliderFloat("Impact yaw", &tuning.counterImpact.yawDeg, -45.0f, 45.0f);
	ImGui::SeparatorText("Counter shot (beats 2-3)");
	ImGui::SliderFloat("Yaw offset", &tuning.counterShot.yawOffsetDeg, 0.0f, 180.0f);
	ImGui::SliderFloat("Pitch", &tuning.counterShot.pitchDeg, -30.0f, 30.0f);
	ImGui::SliderFloat("Distance", &tuning.counterShot.distance, 1.0f, 10.0f);
	ImGui::SliderFloat("Height", &tuning.counterShot.height, 0.0f, 3.0f);
	ImGui::SliderFloat("Blend in", &tuning.counterShot.blendInSeconds, 0.01f, 1.0f);
	ImGui::SliderFloat("Blend out", &tuning.counterShot.blendOutSeconds, 0.01f, 1.5f);
	ImGui::SeparatorText("Hit kick (player's punches)");
	ImGui::SliderFloat("Kick frequency (Hz)", &tuning.sideKick.frequencyHz, 1.0f, 20.0f);
	ImGui::SliderFloat("Kick damping", &tuning.sideKick.damping, 0.05f, 1.0f);
	if (ImGui::Button("Test kick left")) KickSideways(-1.0f, 0.08f);
	ImGui::SameLine();
	if (ImGui::Button("Test kick right")) KickSideways(1.0f, 0.08f);
	ImGui::SeparatorText("Perfect dodge zoom");
	ImGui::SliderFloat("Dodge zoom amount", &tuning.dodgeZoom.amount, 0.0f, 3.0f);
	ImGui::SliderFloat("Dodge zoom in", &tuning.dodgeZoom.inSeconds, 0.01f, 0.5f);
	ImGui::SliderFloat("Dodge zoom out", &tuning.dodgeZoom.outSeconds, 0.01f, 1.0f);
	ImGui::SliderFloat("Dodge min distance", &tuning.dodgeZoom.minDistance, 0.05f, 3.0f);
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
		float zoomed = orbit.distance - m_tuning.dodgeZoom.amount * m_dodgeZoomProperties.weight;
		orbit.distance = (std::max)(zoomed, (std::min)(orbit.distance, m_tuning.dodgeZoom.minDistance));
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
		const PerlinConfig noise{ m_tuning.shake.frequency, 1.0f, m_tuning.shake.octaves };
		offset.x += m_shake.noise.octaveNoise(m_shake.time, noise) * a;
		offset.y += m_shake.noise.octaveNoise(m_shake.time + 1000.0f, noise) * a;
		offset.z += m_shake.noise.octaveNoise(m_shake.time + 2000.0f, noise) * a * 0.5f;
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
	const float probeRadius = m_tuning.collision.probeRadius;
	float freeLength = length;

	if (m_collisionWorld != nullptr)
	{
		// sphere sweep approximated by a cone of 5 rays (中心 + 4 本): from the root to the eye and to 4 points
		// `probeRadius` around it. Starting all at the root means no ray starts inside a wall the player is touching.
		DirectX::XMFLOAT3 side{ d.z, 0.0f, -d.x };                 // horizontal, across the arm
		float sideLength = sqrtf(side.x * side.x + side.z * side.z);
		if (sideLength < 1e-4f) side = { 1.0f, 0.0f, 0.0f }; else { side.x /= sideLength; side.z /= sideLength; }
		DirectX::XMFLOAT3 up{ side.y * d.z - side.z * d.y, side.z * d.x - side.x * d.z, side.x * d.y - side.y * d.x }; // across, the other way
		const float upLength = sqrtf(up.x * up.x + up.y * up.y + up.z * up.z);
		up = { up.x / upLength, up.y / upLength, up.z / upLength };
		const DirectX::XMFLOAT3 offsets[5] = { { 0, 0, 0 }, { side.x * probeRadius, 0, side.z * probeRadius }, { -side.x * probeRadius, 0, -side.z * probeRadius },
			{ up.x * probeRadius, up.y * probeRadius, up.z * probeRadius }, { -up.x * probeRadius, -up.y * probeRadius, -up.z * probeRadius } };
		for (const DirectX::XMFLOAT3& o : offsets)
		{
			float f = 1.0f;
			if (m_collisionWorld->Raycast(root, { eye.x + o.x, eye.y + o.y, eye.z + o.z }, f))
				freeLength = (std::min)(freeLength, f * length - probeRadius); // the probe's centre stops probeRadius before the wall
		}
	}

	if (m_tuning.collision.enemyBlocks && m_enemy != nullptr)
	{
		// vertical cylinder grown by the probe radius: ray vs circle on the ground plane, then the height range
		const DirectX::XMFLOAT3 enemyFeet = m_enemy->transform->GetPosition();
		const float reach = m_collision.enemyRadius + probeRadius;
		const float px = root.x - enemyFeet.x, pz = root.z - enemyFeet.z;
		// |root + d * share - enemy|^2 = reach^2 on the ground plane: quadratic * share^2 + linear * share + constant = 0
		const float quadratic = d.x * d.x + d.z * d.z;
		const float linear = 2.0f * (px * d.x + pz * d.z);
		const float constant = px * px + pz * pz - reach * reach;
		const float discriminant = linear * linear - 4.0f * quadratic * constant;
		if (constant > 0.0f && quadratic > 1e-6f && discriminant >= 0.0f) // constant <= 0: the root is inside it: nothing better to do
		{
			const float share = (-linear - sqrtf(discriminant)) / (2.0f * quadratic);
			const float hitHeight = root.y + d.y * share;
			if (share >= 0.0f && share <= 1.0f && hitHeight >= enemyFeet.y - probeRadius && hitHeight <= enemyFeet.y + m_collision.enemyHeight + probeRadius)
				freeLength = (std::min)(freeLength, share * length);
		}
	}
	// review 6 N6: a hit wins (no minimum arm pushing the eye back into the wall); the body fades instead. The
	// small floor keeps the eye off the look point (a zero view direction asserts in LookAt).
	return std::clamp(freeLength, (std::min)(kMinEyeGap, length), length);
}

DirectX::XMFLOAT3 MainCamera::ResolveCollision(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& look, bool rootAtPlayer)
{
	CollisionProperties& c = m_collision;
	const CameraTuning::Collision& arm = m_tuning.collision;
	// authored shots (the intro) place the camera on purpose; with no player there is no arm
	if (!arm.enabled || m_player == nullptr || m_cinematic.active)
	{
		c.cap = 1e9f;
		c.capVelocity = 0.0f;
		return eye;
	}
	LARGE_INTEGER t0, t1, freq;
	QueryPerformanceCounter(&t0);

	const DirectX::XMFLOAT3 p = m_player->transform->GetPosition();
	const DirectX::XMFLOAT3 chest{ p.x, p.y + arm.chestHeight, p.z };
	DirectX::XMFLOAT3 root = rootAtPlayer ? chest : look;
	if (!rootAtPlayer && m_collisionWorld != nullptr)
	{
		// the look point (the damped pivot trails the player) must not be on the far side of a wall from him
		const DirectX::XMFLOAT3 toLook{ look.x - chest.x, look.y - chest.y, look.z - chest.z };
		const float lookLength = sqrtf(toLook.x * toLook.x + toLook.y * toLook.y + toLook.z * toLook.z);
		float f = 1.0f;
		if (lookLength > 1e-4f && m_collisionWorld->Raycast(chest, look, f))
		{
			const float share = (std::max)(0.0f, f - arm.probeRadius / lookLength);
			root = { chest.x + toLook.x * share, chest.y + toLook.y * share, chest.z + toLook.z * share };
		}
	}
	const DirectX::XMFLOAT3 d{ eye.x - root.x, eye.y - root.y, eye.z - root.z };
	const float length = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
	if (length < 1e-4f) return eye;

	c.lastFreeLength = ProbeArm(root, eye);
	const float jx = root.x - c.lastRoot.x, jy = root.y - c.lastRoot.y, jz = root.z - c.lastRoot.z;
	if (rootAtPlayer != c.lastRootAtPlayer || jx * jx + jy * jy + jz * jz > arm.rootJumpReset * arm.rootJumpReset)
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
	else c.cap = SmoothDamp(c.cap, c.lastFreeLength, c.capVelocity, arm.growBackSeconds, m_frameDt); // slow out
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
	const CameraTuning::OcclusionFade& fade = m_tuning.occlusionFade;
	const float span = (std::max)(fade.solidFrom - fade.goneAt, 1e-3f);
	return std::clamp((gap - fade.goneAt) / span, 0.0f, 1.0f);
}

void MainCamera::BeginEnterBlend()
{
	if (!m_hasLastOrbit) { m_enterBlendTime = -1.0f; return; } // very first state: nothing on screen to blend from
	m_enterFrom = m_lastOrbit;
	m_enterBlendTime = 0.0f;
	m_activeEnterBlendSeconds = m_nextEnterBlendSeconds > 0.0f ? m_nextEnterBlendSeconds : m_tuning.view.enterBlendSeconds;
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
	const CameraTuning::FollowDamping& damping = m_tuning.followDamping;
	d.shown.pivot.x = SmoothDamp(d.shown.pivot.x, target.pivot.x, d.velocity.pivot.x, damping.pivotGroundSeconds, deltaTime);
	d.shown.pivot.z = SmoothDamp(d.shown.pivot.z, target.pivot.z, d.velocity.pivot.z, damping.pivotGroundSeconds, deltaTime);
	d.shown.pivot.y = SmoothDamp(d.shown.pivot.y, target.pivot.y, d.velocity.pivot.y, damping.pivotHeightSeconds, deltaTime);
	const float yawTarget = d.shown.yaw + ShortestAngle(d.shown.yaw, target.yaw); // never the long way round
	d.shown.yaw = SmoothDamp(d.shown.yaw, yawTarget, d.velocity.yaw, angleSmooth, deltaTime);
	d.shown.pitch = SmoothDamp(d.shown.pitch, target.pitch, d.velocity.pitch, angleSmooth, deltaTime);
	d.shown.distance = SmoothDamp(d.shown.distance, target.distance, d.velocity.distance, damping.distanceSeconds, deltaTime);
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
			const CameraTuning::FreeOrbit& orbit = m_tuning.freeOrbit;
			m_camera->m_yaw += -input.GetMouseDeltaX() * orbit.mouseDegPerCount;
			m_camera->m_pitch += -input.GetMouseDeltaY() * orbit.mouseDegPerCount;
			// pad: right stick, same directions as the mouse (stick right = look right, up = look up)
			DirectX::XMFLOAT2 look = input.GetPad().GetRightStick();
			m_camera->m_yaw += -look.x * orbit.padDegPerSec * deltaTime;
			m_camera->m_pitch += look.y * orbit.padDegPerSec * deltaTime;

			if (m_camera->m_pitch > orbit.maxPitchDeg) { m_camera->m_pitch = orbit.maxPitchDeg; }
			if (m_camera->m_pitch < orbit.minPitchDeg) { m_camera->m_pitch = orbit.minPitchDeg; }

			DirectX::XMFLOAT3 playerPos = m_player->transform->GetPosition();
			Orbit target;
			target.pivot = { playerPos.x, playerPos.y + orbit.pivotHeight, playerPos.z };
			target.yaw = m_camera->m_yaw;
			target.pitch = m_camera->m_pitch;
			target.distance = orbit.distance;
			// the input (m_yaw / m_pitch) and the player's move direction stay exact; only what is SHOWN is damped
			Orbit shown = DampOrbit(target, m_tuning.followDamping.angleSeconds, deltaTime);
			shown.pitch = std::clamp(shown.pitch, orbit.minPitchDeg, orbit.maxPitchDeg); // a reversing target can't push it past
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
				target.pivot = { playerPos.x, playerPos.y + m_tuning.freeOrbit.pivotHeight, playerPos.z };
				target.yaw = m_camera->m_yaw;
				target.pitch = m_camera->m_pitch;
				target.distance = m_tuning.freeOrbit.distance;
				m_lockFollow.valid = false; // the enemy comes back: the rig starts from the screen, not an old framing
				ApplyWithEnterBlend(DampOrbit(target, m_tuning.followDamping.angleSeconds, deltaTime), deltaTime);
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
			const CameraTuning::CounterImpact& impact = m_tuning.counterImpact;
			const CameraTuning::CounterShot& shotTuning = m_tuning.counterShot;

			// 1. Start fresh from the base every frame. Nothing below writes back into base or m_camera->m_yaw,
			//    so the blends can't pile up frame after frame, and when w returns to 0 we are back where we started.
			Orbit shown = cProperties.base;

			// 2. Beats 2-3: blend from the base toward the side shot.
			if (cProperties.shotTime >= 0.0f && cProperties.shotA != nullptr && cProperties.shotB != nullptr)
			{
				cProperties.shotTime += deltaTime;
				float w; // 0 = normal framing, 1 = full counter shot
				if (cProperties.shotTime < shotTuning.blendInSeconds)                                    w = cProperties.shotTime / shotTuning.blendInSeconds;
				else if (cProperties.shotTime < cProperties.shotHoldSeconds)                             w = 1.0f;
				else if (cProperties.shotTime < cProperties.shotHoldSeconds + shotTuning.blendOutSeconds) w = 1.0f - (cProperties.shotTime - cProperties.shotHoldSeconds) / shotTuning.blendOutSeconds;
				else { w = 0.0f; cProperties.shotTime = -1.0f; }

				DirectX::XMFLOAT3 a = cProperties.shotA->transform->GetPosition();
				DirectX::XMFLOAT3 b = cProperties.shotB->transform->GetPosition();
				Orbit shot;
				shot.pivot = { (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f + shotTuning.height, (a.z + b.z) * 0.5f };
				shot.yaw = DirectX::XMConvertToDegrees(atan2f(b.x - a.x, b.z - a.z)) + shotTuning.yawOffsetDeg;
				shot.pitch = shotTuning.pitchDeg;
				shot.distance = shotTuning.distance;

				shown = LerpOrbit(cProperties.base, shot, w);
			}

			// 3. Beat 1: impact layer ON TOP of the shot (zoom, yaw nudge, shake).
			if (cProperties.impactTime >= 0.0f)
			{
				cProperties.impactTime += deltaTime;
				if (cProperties.impactTime < impact.zoomSeconds)
				{
					float bump = sinf(cProperties.impactTime / impact.zoomSeconds * DirectX::XM_PI); // 0 -> peak -> 0: nothing jumps when it ends
					shown.distance -= impact.zoomAmount * bump;
					shown.yaw += impact.yawDeg * bump;
				}
				if (cProperties.impactTime < impact.shakeSeconds)
				{
					float falloff = 1.0f - cProperties.impactTime / impact.shakeSeconds; // its OWN duration, so it fades to exactly 0
					const PerlinConfig noise{ impact.shakeFrequency, 1.0f, impact.shakeOctaves };
					shown.pivot.x += cProperties.shakeNoise.octaveNoise(cProperties.impactTime, noise) * impact.shakeAmplitude * falloff;
					shown.pivot.y += cProperties.shakeNoise.octaveNoise(cProperties.impactTime + 1000.0f, noise) * impact.shakeAmplitude * falloff;
				}
				if (cProperties.impactTime >= (std::max)(impact.zoomSeconds, impact.shakeSeconds)) cProperties.impactTime = -1.0f;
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
			const CameraTuning::EventFocus& focus = m_tuning.eventFocus;
			if (f.focusTarget == nullptr) return;

			f.focusTime += deltaTime;
			float progress = std::clamp(f.focusTime / focus.blendSeconds, 0.0f, 1.0f);
			float blend = progress * progress * (3.0f - 2.0f * progress);

			DirectX::XMFLOAT3 targetPos = f.focusTarget->transform->GetPosition();
			Orbit shown;
			shown.pivot.x = f.base.pivot.x + (targetPos.x - f.base.pivot.x) * blend;
			shown.pivot.y = f.base.pivot.y + (targetPos.y + focus.height - f.base.pivot.y) * blend;
			shown.pivot.z = f.base.pivot.z + (targetPos.z - f.base.pivot.z) * blend;
			shown.yaw = f.base.yaw + focus.orbitDegPerSec * f.focusTime;
			shown.pitch = f.base.pitch + (focus.pitchDeg - f.base.pitch) * blend;
			shown.distance = f.base.distance + (focus.distance - f.base.distance) * blend;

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
	const CameraTuning::DodgeZoom& zoom = m_tuning.dodgeZoom;
	if (z.time < zoom.inSeconds)                       w = z.time / zoom.inSeconds;
	else if (z.time < z.holdSeconds)                   w = 1.0f;
	else if (z.time < z.holdSeconds + zoom.outSeconds) w = 1.0f - (z.time - z.holdSeconds) / zoom.outSeconds;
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
	float omega = 2.0f * DirectX::XM_PI * m_tuning.sideKick.frequencyHz;
	float dampingRatio = std::clamp(m_tuning.sideKick.damping, 0.01f, 0.99f);
	float oscillation = sqrtf(1.0f - dampingRatio * dampingRatio);
	float firstSwing = expf(-dampingRatio / oscillation * atanf(oscillation / dampingRatio));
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
		const CameraTuning::SideKick& spring = m_tuning.sideKick;
		float omega = 2.0f * DirectX::XM_PI * spring.frequencyHz;
		const int steps = (std::max)(4, (int)std::ceil(deltaTime * 240.0f)); // a long frame (loading hitch) gets more steps, so it can't blow up
		float h = deltaTime / steps;
		float* x[3] = { &m_kick.offset.x, &m_kick.offset.y, &m_kick.offset.z };
		float* v[3] = { &m_kick.velocity.x, &m_kick.velocity.y, &m_kick.velocity.z };
		for (int s = 0; s < steps; ++s)
			for (int i = 0; i < 3; ++i)
			{
				*v[i] += (-omega * omega * *x[i] - 2.0f * spring.damping * omega * *v[i]) * h;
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
