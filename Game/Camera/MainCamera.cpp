#include "MainCamera.h"
#include "../../Engine/Core/InputManager.h"
#include "../../Engine/Library/imgui/imgui.h"
#include <algorithm>
#include <cmath>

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
	UpdateDodgeZoom(deltatime);
	UpdateShakeAndFov(deltatime);
	GameObject::Update(deltatime); // CameraComponent, then the state machine (see Init)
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
	ImGui::SliderFloat("Lock-on angles", &m_followDamping.lockAngleSmooth, 0.0f, 1.0f);
	ImGui::SliderFloat("Distance", &m_followDamping.distanceSmooth, 0.0f, 1.0f);
	ImGui::SeparatorText("Lock-on (shoulder)");
	ImGui::SliderFloat("Lock side", &m_lockOnProperties.side, -2.0f, 2.0f);
	ImGui::SliderFloat("Lock up", &m_lockOnProperties.up, 0.0f, 4.0f);
	ImGui::SliderFloat("Lock back", &m_lockOnProperties.back, 0.5f, 8.0f);
	ImGui::SliderFloat("Enemy look height", &m_lockOnProperties.enemyLookHeight, 0.0f, 4.0f);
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

void MainCamera::ApplyOrbit(const Orbit& stateOrbit)
{
	Orbit orbit = stateOrbit;
	if (m_dodgeZoomProperties.weight > 0.0f)
	{
		float zoomed = orbit.distance - m_dodgeZoomProperties.zoomAmount * m_dodgeZoomProperties.weight;
		orbit.distance = (std::max)(zoomed, (std::min)(orbit.distance, m_dodgeZoomProperties.minDistance));
	}

	m_lastOrbit = orbit; // un-shaken: blends start from the framing, not from a shaken frame
	m_hasLastOrbit = true;
	if (m_shake.time >= 0.0f)
	{
		float k = m_shake.time / m_shake.seconds;
		float envelope = k < m_shake.sustain ? 1.0f : 1.0f - (k - m_shake.sustain) / (std::max)(1.0f - m_shake.sustain, 0.001f);
		if (m_shake.rampIn > 0.0f) envelope *= (std::min)(1.0f, m_shake.time / m_shake.rampIn);
		float a = m_shake.amplitude * std::clamp(envelope, 0.0f, 1.0f);
		orbit.pivot.x += m_shake.noise.octaveNoise(m_shake.time, m_shake.config) * a;
		orbit.pivot.y += m_shake.noise.octaveNoise(m_shake.time + 1000.0f, m_shake.config) * a;
		orbit.pivot.z += m_shake.noise.octaveNoise(m_shake.time + 2000.0f, m_shake.config) * a * 0.5f;
	}

	orbit.pivot.x += m_kick.offset.x;
	orbit.pivot.y += m_kick.offset.y;
	orbit.pivot.z += m_kick.offset.z;

	float yawRad = DirectX::XMConvertToRadians(orbit.yaw);
	float pitchRad = DirectX::XMConvertToRadians(orbit.pitch);

	// Same forward-vector convention as the old free-fly camera: this is the direction the camera LOOKS.
	// The camera itself sits behind the pivot along the opposite of that direction, at `distance`.
	DirectX::XMFLOAT3 forward{
		cosf(pitchRad) * sinf(yawRad),
		sinf(pitchRad),
		cosf(pitchRad) * cosf(yawRad)
	};

	transform->SetPosition(
		orbit.pivot.x - forward.x * orbit.distance,
		orbit.pivot.y - forward.y * orbit.distance,
		orbit.pivot.z - forward.z * orbit.distance
	);
	m_camera->SetLookAt(orbit.pivot); // overrides the yaw/pitch-derived `m_at` that CameraComponent::Update() computed this frame
}

void MainCamera::BeginEnterBlend()
{
	if (!m_hasLastOrbit) { m_enterBlendTime = -1.0f; return; } // very first state: nothing on screen to blend from
	m_enterFrom = m_lastOrbit;
	m_enterBlendTime = 0.0f;
	m_activeEnterBlendSeconds = m_nextEnterBlendSeconds > 0.0f ? m_nextEnterBlendSeconds : m_enterBlendSeconds;
	m_nextEnterBlendSeconds = -1.0f;
}

void MainCamera::ApplyWithEnterBlend(const Orbit& target, float deltaTime)
{
	if (m_enterBlendTime < 0.0f) { ApplyOrbit(target); return; }

	m_enterBlendTime += deltaTime;
	float t = std::clamp(m_enterBlendTime / m_activeEnterBlendSeconds, 0.0f, 1.0f);
	if (t >= 1.0f) m_enterBlendTime = -1.0f;
	t = t * t * (3.0f - 2.0f * t); // smoothstep: eases out of the old framing and into the new one
	ApplyOrbit(LerpOrbit(m_enterFrom, target, t)); // blends pivot + angles + distance, so the camera swings around the arc instead of cutting through the player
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
	// stable at any frame time; dt = 0 (hit-stop) leaves it where it is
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
			ApplyWithEnterBlend(DampOrbit(target, m_followDamping.angleSmooth, deltaTime), deltaTime);
		}
	);

	StateNode<State> lockOn(L"LockOn");
	lockOn.AddTransition(State::FreeCamera, [this] { return !IsLockedOn(); });
	lockOn.SetOnEnter([this] { BeginEnterBlend(); m_damper.valid = false; });
	lockOn.SetOnUpdate([this](float deltaTime)
		{
			if (m_player == nullptr) return;

			DirectX::XMFLOAT3 playerPos = m_player->transform->GetPosition();
			Orbit target;

			if (m_enemy == nullptr) // nothing to look at: hold the free-camera framing
			{
				target.pivot = { playerPos.x, playerPos.y + m_freeCameraProperties.pivotHeight, playerPos.z };
				target.yaw = m_camera->m_yaw;
				target.pitch = m_camera->m_pitch;
				target.distance = m_freeCameraProperties.orbitDistance;
				ApplyWithEnterBlend(DampOrbit(target, m_followDamping.angleSmooth, deltaTime), deltaTime);
				return;
			}

			LockOnProperties& lock = m_lockOnProperties;
			DirectX::XMFLOAT3 enemyPos = m_enemy->transform->GetPosition();

			// 1. Eye: "behind the right shoulder" is written in the player's own space (facing the enemy),
			//    then turned by the player->enemy angle into world X/Z.
			//    Right-handed, Y-up (same as Player::ReadInput): forward = (sin, 0, cos), right = (-cos, 0, sin).
			float axisYawRad = atan2f(enemyPos.x - playerPos.x, enemyPos.z - playerPos.z);
			DirectX::XMFLOAT3 forward{ sinf(axisYawRad), 0.0f, cosf(axisYawRad) };
			DirectX::XMFLOAT3 right{ -cosf(axisYawRad), 0.0f, sinf(axisYawRad) };
			DirectX::XMFLOAT3 eye{
				playerPos.x + right.x * lock.side - forward.x * lock.back,
				playerPos.y + lock.up,
				playerPos.z + right.z * lock.side - forward.z * lock.back
			};

			// 2. Look: the enemy's chest
			DirectX::XMFLOAT3 look{ enemyPos.x, enemyPos.y + lock.enemyLookHeight, enemyPos.z };

			// 3. The same framing as an Orbit: the enter blend, dodge zoom and counter keep working unchanged
			target = OrbitFromLook(eye, look);

			// m_yaw is also the player's move direction (Player::ReadInput): the player->enemy axis, so W walks
			// straight at the enemy and A/D circle it (the look yaw is a few degrees off because of `side`)
			m_camera->m_yaw = DirectX::XMConvertToDegrees(axisYawRad);
			m_camera->m_pitch = target.pitch;
			ApplyWithEnterBlend(DampOrbit(target, m_followDamping.lockAngleSmooth, deltaTime), deltaTime);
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
	m_stateMachine->AddAnyTransition(State::EventFocus, [this] { return m_eventFocusProperties.focusTarget != nullptr; });
	m_stateMachine->AddAnyTransition(State::Cinematic, [this] { return m_cinematic.active && m_stateMachine->GetCurrentState() != State::Cinematic; });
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
	// kick spring: a = -omega^2 x - 2 damping omega v, in 4 small steps so it stays stable. Real time: it plays
	// through the hit stop.
	{
		float omega = 2.0f * DirectX::XM_PI * m_kick.frequency;
		float h = deltaTime / 4.0f;
		float* x[3] = { &m_kick.offset.x, &m_kick.offset.y, &m_kick.offset.z };
		float* v[3] = { &m_kick.velocity.x, &m_kick.velocity.y, &m_kick.velocity.z };
		for (int s = 0; s < 4; ++s)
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
