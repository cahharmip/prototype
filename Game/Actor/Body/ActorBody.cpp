#include "ActorBody.h"
#include "BodyMotor.h"
#include "../Runtime/Actor.h"
#include "../../../Engine/Library/nlohmann/json.hpp"
#include "../../../Engine/Core/ResourceManager.h"
#include "../../../Engine/Component/MeshRenderer.h"
#include "../../../Engine/Component/Animator.h"
#include "../../../Engine/Component/Skeleton.h"
#include "../../../Engine/Component/TimelinePlaylist.h"
#include "../../../Engine/Component/Collider.h"
#include "../../../Engine/Component/CapsuleCollider.h"
#include "../../../Engine/Component/SphereCollider.h"
#include "../../GameObject/HitMotion.h"
#include "../../GameObject/StageMover.h"
#include "../../Timeline/ClipTimeline.h"
#include <filesystem>
#include <fstream>
#include <sstream>

using nlohmann::json;

ActorBody::ActorBody()
{
	// the update order is the legacy Player's (its state machine sat between Animator and TimelinePlaylist; the
	// behavior now runs before every object, DemoScene::UpdateActors): the playlist moves the pose, then the
	// colliders follow the bones
	m_mesh = AddComponent<MeshRenderer>();
	m_skeleton = AddComponent<Skeleton>();
	m_animator = AddComponent<Animator>();
	m_playlist = AddComponent<TimelinePlaylist>();
	m_collider = AddComponent<Collider>();
	AddComponent<HitMotion>(); // the Director's pushback / knockback verbs move it through this
	AddComponent<StageMover>(); // its steps meet the arena (S9a); the fight scene gives it the stage
	m_motor = AddComponent<BodyMotor>();
}

ActorBody::~ActorBody()
{
	// the actor outlives nothing of the body's: its hook points at this body, drop it
	if (m_actor != nullptr) m_actor->beforeBehavior = nullptr;
}

bool ActorBody::Load(const std::string& actorFile, std::vector<std::string>& problems)
{
	const size_t before = problems.size();
	std::ifstream f(actorFile, std::ios::binary);
	if (!f) { problems.push_back("cannot open " + actorFile); return false; }
	std::stringstream ss;
	ss << f.rdbuf();
	BodyDef def;
	if (!ParseBody(ss.str(), def, problems)) return false;

	for (const ClipDef& c : def.clips)
		if (!ResourceManager::GetInstance().LoadAnimation(c.file, c.id, def.model))
			problems.push_back("body.clips: cannot load \"" + c.id + "\" from " + c.file);
	if (!m_mesh->Load(def.model, "")) problems.push_back("body: cannot load the model " + def.model);
	if (problems.size() != before) return false;

	m_def = std::move(def);
	// the material file names the maps + the material ID map (one slot per material)
	m_materials = &ResourceManager::GetInstance().GetMaterialSet(m_def.materials);
	if (!m_materials->file.materialIdMap.empty()) m_mesh->SplitIntoSlots(m_materials->file.materialIdMap, m_materials->file.SlotCount());
	m_loaded = true;
	return true;
}

bool ActorBody::CheckBodyText(const std::string& actorText, std::vector<std::string>& problems)
{
	const size_t before = problems.size();
	BodyDef def;
	ParseBody(actorText, def, problems);
	// what Load would fail to open, found without loading it (the editor has no scene to load into). Checked even
	// when the parse found problems, so one refusal lists all of them (Q-13); an empty path is already a problem.
	auto exists = [&](const std::string& file, const std::string& what)
	{
		std::error_code ec;
		if (!file.empty() && !std::filesystem::is_regular_file(file, ec)) problems.push_back(what + ": the file " + file + " does not exist");
	};
	exists(def.model, "body.model");
	exists(def.materials, "body.materials");
	exists(def.vertexShader, "body.vertexShader");
	for (const ClipDef& c : def.clips) exists(c.file, "body.clips (" + c.id + ")");
	return problems.size() == before;
}

bool ActorBody::ParseBody(const std::string& actorText, BodyDef& def, std::vector<std::string>& problems)
{
	const size_t before = problems.size();
	const json root = json::parse(actorText, nullptr, false);
	auto b = root.is_object() ? root.find("body") : root.end();
	if (!root.is_object() || b == root.end() || !b->is_object()) { problems.push_back("body: missing (model, clips, colliders)"); return false; }
	const json& body = *b;

	auto text = [&](const json& j, const char* key, std::string& out, const std::string& where)
	{
		auto it = j.find(key);
		if (it == j.end() || !it->is_string() || it->get<std::string>().empty()) { problems.push_back(where + ": \"" + key + "\" must be non-empty text"); return false; }
		out = it->get<std::string>();
		return true;
	};
	auto number = [&](const json& j, const char* key, float& out, const std::string& where)
	{
		auto it = j.find(key);
		if (it == j.end() || !it->is_number()) { problems.push_back(where + ": \"" + key + "\" must be a number"); return false; }
		out = it->get<float>();
		return true;
	};
	auto flag = [&](const json& j, const char* key, bool& out, const std::string& where)
	{
		auto it = j.find(key);
		if (it == j.end()) return;
		if (!it->is_boolean()) problems.push_back(where + ": \"" + key + "\" must be true / false");
		else out = it->get<bool>();
	};

	text(body, "model", def.model, "body");
	text(body, "materials", def.materials, "body");
	text(body, "vertexShader", def.vertexShader, "body");
	number(body, "scale", def.scale, "body");
	number(body, "yaw", def.yaw, "body");
	text(body, "standClip", def.standClip, "body");
	text(body, "lockOnAction", def.lockOnAction, "body");
	text(body, "moveAction", def.moveAction, "body");
	auto clips = body.find("clips");
	if (clips == body.end() || !clips->is_array() || clips->empty()) problems.push_back("body: \"clips\" needs at least one clip");
	else
		for (size_t i = 0; i < clips->size(); ++i)
		{
			const std::string w = "body.clips[" + std::to_string(i) + "]";
			ClipDef c;
			if (text((*clips)[i], "id", c.id, w) & text((*clips)[i], "file", c.file, w)) def.clips.push_back(c);
		}
	bool standKnown = false;
	for (const ClipDef& c : def.clips) standKnown |= c.id == def.standClip;
	if (!def.standClip.empty() && !standKnown) problems.push_back("body: \"standClip\" \"" + def.standClip + "\" is not one of its clips");

	auto colliders = body.find("colliders");
	if (colliders == body.end() || !colliders->is_array()) problems.push_back("body: \"colliders\" is missing");
	else
		for (size_t i = 0; i < colliders->size(); ++i)
		{
			const json& cj = (*colliders)[i];
			std::string w = "body.colliders[" + std::to_string(i) + "]";
			ColliderDef c;
			if (!cj.is_object()) { problems.push_back(w + ": must be an object"); continue; }
			text(cj, "id", c.id, w);
			w += " (" + c.id + ")";
			std::string shape, role;
			if (text(cj, "shape", shape, w) && shape != "capsule" && shape != "sphere") problems.push_back(w + ": \"shape\" must be capsule / sphere");
			c.sphere = shape == "sphere";
			if (text(cj, "role", role, w) && role != "attack" && role != "hurt") problems.push_back(w + ": \"role\" must be attack / hurt");
			c.attack = role == "attack";
			flag(cj, "enabled", c.enabled, w);
			number(cj, "radius", c.radius, w);
			auto limb = cj.find("limb");
			c.onLimb = limb != cj.end();
			if (c.onLimb)
			{
				if (c.sphere) problems.push_back(w + ": a \"limb\" collider is a capsule");
				if (!limb->is_object()) problems.push_back(w + ": \"limb\" must be an object");
				else
				{
					text(*limb, "from", c.from, w + ".limb");
					text(*limb, "joint", c.joint, w + ".limb");
					number(*limb, "reach", c.reach, w + ".limb");
					number(*limb, "back", c.back, w + ".limb");
				}
			}
			else
			{
				text(cj, "bone", c.bone, w);
				if (!c.sphere) number(cj, "halfHeight", c.halfHeight, w);
			}
			if (auto o = cj.find("offset"); o != cj.end())
			{
				if (!o->is_array() || o->size() != 3 || !(*o)[0].is_number() || !(*o)[1].is_number() || !(*o)[2].is_number())
					problems.push_back(w + ": \"offset\" must be [x, y, z]");
				else c.offset = { (*o)[0].get<float>(), (*o)[1].get<float>(), (*o)[2].get<float>() };
			}
			if (cj.contains("strikeSide")) number(cj, "strikeSide", c.strikeSide, w);
			flag(cj, "strikePoint", c.strikePoint, w);
			for (const ColliderDef& other : def.colliders)
				if (other.id == c.id) problems.push_back(w + ": collider id \"" + c.id + "\" is used twice");
			def.colliders.push_back(c);
		}
	return problems.size() == before;
}

void ActorBody::Init(ID3D11Device* device)
{
	transform->SetRotation(0.0f, m_def.yaw, 0.0f);
	GameObject::Init(device);
	if (!m_loaded) return; // refused (already reported): an empty body, nothing to draw or hit
	const std::wstring shader = Debug::ToWideString(m_def.vertexShader.c_str());
	ApplyMaterialSet(device, *m_mesh, *m_materials, shader.c_str());
	SetupColliders();
	m_skeleton->BindMesh(m_mesh->GetMeshData());
	// what it stands in until a state plays something (and all it ever plays on the title)
	m_playlist->AddTimeline(new ClipTimeline(m_animator, m_def.standClip.c_str(), true), m_def.standClip);
	m_playlist->Play(m_def.standClip);
}

void ActorBody::SetupColliders()
{
	m_collider->SetOnProcessHitInfo([this](std::vector<HitInfo> hits) { return ClassifyHit(hits); });
	for (const ColliderDef& c : m_def.colliders)
	{
		BaseCollider* box = nullptr;
		if (c.onLimb)
		{
			// placed every frame along the limb (PlaceOnLimb); the start size is replaced before the first hit check
			box = m_collider->AddCapsuleCollider(c.id, DirectX::XMMatrixIdentity(), c.radius, (c.reach - c.back) * 0.5f, { 0.0f, 1.0f, 0.0f }, c.offset, c.enabled);
			const ColliderDef* def = &c;
			box->AddOnUpdate([this, box, def](float) { PlaceOnLimb(box, *def); });
		}
		else
		{
			const DirectX::XMMATRIX at = m_skeleton->GetBoneWorldTransform(c.bone);
			if (c.sphere) box = m_collider->AddSphereCollider(c.id, at, c.radius, c.offset, c.enabled);
			else box = m_collider->AddCapsuleCollider(c.id, at, c.radius, c.halfHeight, { 0.0f, 1.0f, 0.0f }, c.offset, c.enabled);
			const std::string bone = c.bone;
			box->AddOnUpdate([this, box, bone](float) { box->SetCenter(m_skeleton->GetBoneWorldTransform(bone)); });
		}
		m_colliders.push_back(box);
	}
}

// A capsule that starts at a joint and reaches FORWARD along the limb (forearm -> fist, thigh -> knee), so it covers a
// little air in front of the fist: easy to land, still reads as contact.
void ActorBody::PlaceOnLimb(BaseCollider* box, const ColliderDef& def)
{
	using namespace DirectX;
	XMVECTOR from = m_skeleton->GetBoneWorldTransform(def.from).r[3];
	XMVECTOR joint = m_skeleton->GetBoneWorldTransform(def.joint).r[3];
	XMVECTOR dir = XMVectorSubtract(joint, from);
	if (XMVectorGetX(XMVector3LengthSq(dir)) < 1e-8f) dir = XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f);
	dir = XMVector3Normalize(dir);

	// an unscaled frame whose Y axis points along the limb: the capsule axis (local Y) and the offset are in world units
	XMVECTOR helper = fabsf(XMVectorGetY(dir)) > 0.9f ? XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f) : XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
	XMVECTOR side = XMVector3Normalize(XMVector3Cross(helper, dir));
	XMVECTOR third = XMVector3Cross(side, dir);
	XMMATRIX frame(side, dir, third, XMVectorSetW(joint, 1.0f));

	CapsuleCollider* capsule = static_cast<CapsuleCollider*>(box);
	capsule->SetRadius(def.radius);
	capsule->SetHalfHeight((def.reach - def.back) * 0.5f);
	capsule->SetCenterOffset({ 0.0f, (def.reach + def.back) * 0.5f, 0.0f });
	capsule->SetCenter(frame);
}

void ActorBody::AttachActor(ActorRuntime* actor)
{
	m_actor = actor;
	if (actor == nullptr) return;
	actor->body = this;
	m_moveAction = actor->input.Find(m_def.moveAction);
	m_lockOnAction = actor->input.Find(m_def.lockOnAction);
	if (m_moveAction < 0 || !actor->input.Defs()[m_moveAction].isAxis)
		Debug::Log(L"ActorBody: \"" + Debug::ToWideString(m_def.moveAction.c_str()) + L"\" is not an axis input action of " + Debug::ToWideString(actor->id.c_str()) + L": it never moves\n");
	if (m_lockOnAction < 0)
		Debug::Log(L"ActorBody: no input action \"" + Debug::ToWideString(m_def.lockOnAction.c_str()) + L"\" on " + Debug::ToWideString(actor->id.c_str()) + L": lock-on never toggles\n");
	actor->beforeBehavior = [this](ActorRuntime& a) { BeforeBehavior(a); };
}

void ActorBody::BeforeBehavior(ActorRuntime& actor)
{
	if (m_motor->IsScripted())
	{
		// a script drives it: nothing the pad does counts, and the run-in "holds" the move (its world direction is
		// the motor's; the axis only needs to say "held" for the rows)
		actor.input.ClearThisTick();
		const DirectX::XMFLOAT3 m = m_motor->ScriptedMove();
		if (m_moveAction >= 0) actor.input.InjectAxis(m_moveAction, { m.x, m.z });
		m_motor->ReadMove({});
		return;
	}
	m_motor->ReadMove(m_moveAction >= 0 ? actor.input.Axis(m_moveAction) : InputAxisValue{});
	if (m_lockOnAction >= 0 && actor.input.PressedNow(m_lockOnAction)) m_motor->ToggleLockOn();
}

bool ActorBody::IsDead() const
{
	return m_actor != nullptr && m_actor->attributes.ValueOr(kHpAttribute, 1.0f) <= 0.0f;
}

HitResult ActorBody::ClassifyHit(const std::vector<HitInfo>& hits)
{
	if (IsDead() || m_actor == nullptr) return HitResult{}; // a body on the floor takes no more hits
	GameObject* hitBy = nullptr;
	for (const HitInfo& info : hits)
	{
		if (IsAttackCollider(info.owner)) continue; // our own fists / knee
		const GameObject* other = info.collide->owner;
		IAttacker* otherAttacker = dynamic_cast<IAttacker*>(info.collide->owner);
		if (otherAttacker == nullptr || !otherAttacker->IsAttackCollider(info.collide)) continue;
		const uint32_t attackId = otherAttacker->GetAttackId();
		auto it = m_lastHitAttackId.find(other);
		if (it != m_lastHitAttackId.end() && it->second == attackId) continue;
		m_lastHitAttackId[other] = attackId;
		hitBy = info.collide->owner;
	}
	HitResult result{};
	if (hitBy == nullptr) return result;
	result.attacker = hitBy;
	result.victim = this;
	result.type = HitType::Normal;
	for (const HitRule& rule : m_actor->hitRules)
	{
		if (!m_actor->behavior.AllTrue(rule.when)) continue;
		result.type = rule.hitType == "Absorbed" ? HitType::Absorbed : HitType::PerfectDodge;
		break;
	}
	static const wchar_t* kNames[] = { L"None", L"Normal", L"Absorbed", L"Counter", L"PerfectDodge" };
	Debug::Log(L"Actor " + Debug::ToWideString(m_actor->id.c_str()) + L": hit, " + kNames[(int)result.type] + L" (state " +
		Debug::ToWideString(StateName()) + L")\n");
	return result;
}

BaseCollider* ActorBody::FindCollider(const std::string& id) const
{
	for (size_t i = 0; i < m_def.colliders.size() && i < m_colliders.size(); ++i)
		if (m_def.colliders[i].id == id) return m_colliders[i];
	return nullptr;
}

bool ActorBody::HasClip(const std::string& id) const
{
	for (const ClipDef& c : m_def.clips) if (c.id == id) return true;
	return false;
}

GameObject* ActorBody::CurrentTarget() const { return m_motor != nullptr ? m_motor->LockTarget() : nullptr; }

void ActorBody::BeginAttack(const std::string& tag, bool isCounter, SwingSide swing)
{
	++m_attackId;
	m_attackTag = tag;
	m_isCounter = isCounter;
	m_swing = swing;
}

bool ActorBody::IsAttackCollider(const BaseCollider* collider) const
{
	for (size_t i = 0; i < m_colliders.size(); ++i)
		if (m_colliders[i] == collider) return m_def.colliders[i].attack;
	return false;
}

float ActorBody::StrikeSide() const
{
	for (size_t i = 0; i < m_colliders.size(); ++i)
		if (m_def.colliders[i].strikeSide != 0.0f && m_colliders[i]->IsEnabled()) return m_def.colliders[i].strikeSide;
	return 0.0f;
}

bool ActorBody::StrikePoint(DirectX::XMFLOAT3& out) const
{
	for (size_t i = 0; i < m_colliders.size(); ++i)
		if (m_def.colliders[i].strikePoint) { out = m_colliders[i]->GetCenterPosition(); return true; }
	return false;
}

AttributeSet* ActorBody::Attributes() { return m_actor != nullptr ? &m_actor->attributes : nullptr; }
const EffectSet* ActorBody::Effects() const { return m_actor != nullptr ? &m_actor->effects : nullptr; }
EventBoard* ActorBody::Events() { return m_actor != nullptr ? &m_actor->events : nullptr; }

const char* ActorBody::StateName() const
{
	const StateDef* s = m_actor != nullptr ? m_actor->behavior.Current() : nullptr;
	return s != nullptr ? s->id.c_str() : "-";
}

const char* ActorBody::ActorId() const { return m_actor != nullptr ? m_actor->id.c_str() : ""; }

DirectX::XMFLOAT3 ActorBody::BodyCenter() const
{
	// the first hurt collider (the torso)
	for (size_t i = 0; i < m_colliders.size(); ++i)
		if (!m_def.colliders[i].attack) return m_colliders[i]->GetCenterPosition();
	return transform->GetPosition();
}
