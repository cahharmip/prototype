#include "ActorBody.h"
#include "../../../Engine/Core/VfxLibrary.h"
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
	AddComponent<HitMotion>(); // the Director's pushback / knockback actions move it through this
	AddComponent<StageMover>(); // its steps meet the arena (S9a); the fight scene gives it the stage
	m_motor = AddComponent<BodyMotor>();
}

ActorBody::~ActorBody()
{
	// the actor outlives nothing of the body's: its hooks point at this body, drop them
	if (m_actor != nullptr)
	{
		m_actor->beforeBehavior = nullptr;
		if (m_controller != nullptr) m_actor->controller = nullptr;
	}
}

bool ActorBody::Load(const std::string& actorFile, std::vector<std::string>& problems)
{
	BodyDef def;
	if (!ParseBodyFile(actorFile, def, problems)) return false;
	if (!LoadBodyFiles(def, *m_mesh, m_materials, problems)) return false;
	m_def = std::move(def);
	const size_t before = problems.size();
	LoadParts(actorFile, problems);
	if (problems.size() != before) return false;
	m_loaded = true;
	return true;
}

bool ActorBody::ParseBodyFile(const std::string& actorFile, BodyDef& def, std::vector<std::string>& problems)
{
	std::ifstream f(actorFile, std::ios::binary);
	if (!f) { problems.push_back("cannot open " + actorFile); return false; }
	std::stringstream ss;
	ss << f.rdbuf();
	return ParseBody(ss.str(), def, problems);
}

bool ActorBody::LoadBodyFiles(const BodyDef& def, MeshRenderer& mesh, MaterialSet*& materials, std::vector<std::string>& problems)
{
	const size_t before = problems.size();
	for (const ClipDef& c : def.clips)
		if (!ResourceManager::GetInstance().LoadAnimation(c.file, c.id, def.model))
			problems.push_back("body.clips: cannot load \"" + c.id + "\" from " + c.file);
	if (!mesh.Load(def.model, "")) problems.push_back("body: cannot load the model " + def.model);
	if (problems.size() != before) return false;

	// the material file names the maps + the material ID map (one slot per material)
	materials = &ResourceManager::GetInstance().GetMaterialSet(def.materials);
	if (!materials->file.materialIdMap.empty()) mesh.SplitIntoSlots(materials->file.materialIdMap, materials->file.SlotCount());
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
	auto vec3 = [&](const json& j, const char* key, DirectX::XMFLOAT3& out, const std::string& where)
	{
		auto it = j.find(key);
		if (it == j.end()) return;
		if (!it->is_array() || it->size() != 3 || !(*it)[0].is_number() || !(*it)[1].is_number() || !(*it)[2].is_number())
			problems.push_back(where + ": \"" + key + "\" must be [x, y, z]");
		else out = { (*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>() };
	};

	text(body, "model", def.model, "body");
	text(body, "materials", def.materials, "body");
	text(body, "vertexShader", def.vertexShader, "body");
	number(body, "scale", def.scale, "body");
	number(body, "yaw", def.yaw, "body");
	text(body, "standClip", def.standClip, "body");
	// a body no pad drives (its brain is code) names neither
	if (body.contains("lockOnAction")) text(body, "lockOnAction", def.lockOnAction, "body");
	if (body.contains("moveAction")) text(body, "moveAction", def.moveAction, "body");
	if (body.contains("centerBone")) text(body, "centerBone", def.centerBone, "body");
	flag(body, "newAttackPerBoxOpening", def.newAttackPerBoxOpening, "body");
	flag(body, "behaviorInBody", def.behaviorInBody, "body");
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
			if (text(cj, "role", role, w) && role != "attack" && role != "hurt" && role != "counter")
				problems.push_back(w + ": \"role\" must be attack / hurt / counter");
			c.role = role == "attack" ? ColliderRole::Attack : role == "counter" ? ColliderRole::Counter : ColliderRole::Hurt;
			flag(cj, "enabled", c.enabled, w);
			number(cj, "radius", c.radius, w);
			auto limb = cj.find("limb");
			auto between = cj.find("between");
			c.onLimb = limb != cj.end();
			if (c.onLimb && between != cj.end()) problems.push_back(w + ": a collider is on a \"limb\" or \"between\" two bones, not both");
			if (c.onLimb)
			{
				// a capsule lies from `back` to `reach` past the joint; a sphere sits at `reach` (a ball on the fist)
				if (!limb->is_object()) problems.push_back(w + ": \"limb\" must be an object");
				else
				{
					text(*limb, "from", c.from, w + ".limb");
					text(*limb, "joint", c.joint, w + ".limb");
					number(*limb, "reach", c.reach, w + ".limb");
					number(*limb, "back", c.back, w + ".limb");
				}
			}
			else if (between != cj.end())
			{
				if (!c.sphere) problems.push_back(w + ": a \"between\" collider is a sphere");
				if (cj.contains("bone")) problems.push_back(w + ": a \"between\" collider has no \"bone\" (it sits between its two)");
				if (cj.contains("offset")) problems.push_back(w + ": a \"between\" collider has no \"offset\" (no bone frame to offset in)");
				const json& bj = *between;
				if (!bj.is_array() || bj.size() != 2 || !bj[0].is_string() || !bj[1].is_string() || bj[0].get<std::string>().empty() || bj[1].get<std::string>().empty())
					problems.push_back(w + ": \"between\" must be [bone, bone]");
				else { c.betweenA = bj[0].get<std::string>(); c.betweenB = bj[1].get<std::string>(); }
			}
			else
			{
				text(cj, "bone", c.bone, w);
				if (!c.sphere) number(cj, "halfHeight", c.halfHeight, w);
			}
			if (cj.contains("axis") && (c.sphere || c.onLimb)) problems.push_back(w + ": \"axis\" is for a capsule on a bone (a limb capsule points along its limb)");
			vec3(cj, "axis", c.axis, w);
			vec3(cj, "offset", c.offset, w);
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
	Assemble();
}

void ActorBody::Assemble()
{
	if (!m_loaded) return;
	SetupColliders();
	m_skeleton->BindMesh(m_mesh->GetMeshData());
	// what it stands in until a state plays something (and all it ever plays on the title); a body whose file names
	// its states' timelines stands in what its first state plays
	if (m_stateTimelines.empty())
	{
		m_playlist->AddTimeline(new ClipTimeline(m_animator, m_def.standClip.c_str(), true), m_def.standClip);
		m_playlist->Play(m_def.standClip);
	}
	AssembleParts();
}

void ActorBody::SetupColliders()
{
	m_collider->SetOnProcessHitInfo([this](std::vector<HitInfo> hits) { return ClassifyHit(hits); });
	m_colliders = BuildColliders(*m_collider, *m_skeleton, m_def.colliders);
}

std::vector<BaseCollider*> ActorBody::BuildColliders(Collider& collider, Skeleton& skeleton, const std::vector<ColliderDef>& defs)
{
	std::vector<BaseCollider*> boxes;
	Skeleton* bones = &skeleton;
	for (const ColliderDef& c : defs)
	{
		BaseCollider* box = nullptr;
		if (c.onLimb)
		{
			// placed every frame along the limb (PlaceOnLimb); the start size is replaced before the first hit check
			if (c.sphere) box = collider.AddSphereCollider(c.id, DirectX::XMMatrixIdentity(), c.radius, {}, c.enabled);
			else box = collider.AddCapsuleCollider(c.id, DirectX::XMMatrixIdentity(), c.radius, (c.reach - c.back) * 0.5f, { 0.0f, 1.0f, 0.0f }, c.offset, c.enabled);
			const ColliderDef* def = &c;
			box->AddOnUpdate([bones, box, def](float) { PlaceOnLimb(*bones, box, *def); });
		}
		else if (c.Between())
		{
			// no bone frame: the point halfway between both bones (two hands coming down together)
			box = collider.AddSphereCollider(c.id, DirectX::XMMatrixIdentity(), c.radius, {}, c.enabled);
			box->AddOnUpdate([bones, box, a = c.betweenA, b = c.betweenB](float)
				{
					const DirectX::XMVECTOR middle = DirectX::XMVectorScale(
						DirectX::XMVectorAdd(bones->GetBoneWorldTransform(a).r[3], bones->GetBoneWorldTransform(b).r[3]), 0.5f);
					box->SetCenter(DirectX::XMMatrixTranslationFromVector(middle));
				});
		}
		else
		{
			const DirectX::XMMATRIX at = skeleton.GetBoneWorldTransform(c.bone);
			if (c.sphere) box = collider.AddSphereCollider(c.id, at, c.radius, c.offset, c.enabled);
			else box = collider.AddCapsuleCollider(c.id, at, c.radius, c.halfHeight, c.axis, c.offset, c.enabled);
			box->AddOnUpdate([bones, box, bone = c.bone](float) { box->SetCenter(bones->GetBoneWorldTransform(bone)); });
		}
		if (c.role == ColliderRole::Counter) box->SetDebugColor({ 1.0f, 0.5f, 0.0f, 0.9f }); // orange: not a hurtbox
		boxes.push_back(box);
	}
	return boxes;
}

void ActorBody::SetRadius(BaseCollider* box, float radius)
{
	if (box == nullptr) return;
	if (box->GetShape() == ColliderShape::Sphere) static_cast<SphereCollider*>(box)->SetRadius(radius);
	else static_cast<CapsuleCollider*>(box)->SetRadius(radius);
}

// A capsule that starts at a joint and reaches FORWARD along the limb (forearm -> fist, thigh -> knee), so it covers a
// little air in front of the fist: easy to land, still reads as contact.
void ActorBody::PlaceOnLimb(Skeleton& skeleton, BaseCollider* box, const ColliderDef& def)
{
	using namespace DirectX;
	XMVECTOR from = skeleton.GetBoneWorldTransform(def.from).r[3];
	XMVECTOR joint = skeleton.GetBoneWorldTransform(def.joint).r[3];
	XMVECTOR dir = XMVectorSubtract(joint, from);
	if (XMVectorGetX(XMVector3LengthSq(dir)) < 1e-8f) dir = XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f);
	dir = XMVector3Normalize(dir);

	if (def.sphere)
	{
		// a ball at the limb's end: reach metres past the joint, along the limb
		SphereCollider* sphere = static_cast<SphereCollider*>(box);
		sphere->SetRadius(def.radius);
		sphere->SetCenter(XMMatrixTranslationFromVector(XMVectorAdd(joint, XMVectorScale(dir, def.reach))));
		return;
	}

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
	m_moveAction = m_def.moveAction.empty() ? -1 : actor->input.Find(m_def.moveAction);
	m_lockOnAction = m_def.lockOnAction.empty() ? -1 : actor->input.Find(m_def.lockOnAction);
	if (!m_def.moveAction.empty() && (m_moveAction < 0 || !actor->input.Defs()[m_moveAction].isAxis))
		Debug::Log(L"ActorBody: \"" + Debug::ToWideString(m_def.moveAction.c_str()) + L"\" is not an axis input action of " + Debug::ToWideString(actor->id.c_str()) + L": it never moves\n");
	if (!m_def.lockOnAction.empty() && m_lockOnAction < 0)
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
	// what it is, for its behavior's rows, when its file declares the event: down, a phase left, a counter let go
	const bool holds[] = { IsDead(), m_phases.PhasesLeft() > 0, m_counterReleased };
	for (size_t i = 0; i < m_bodyEvents.size() && i < std::size(holds); ++i)
		if (holds[i] && m_bodyEvents[i] >= 0) actor.events.Post(actor.eventDecls[m_bodyEvents[i]].Make());
}

bool ActorBody::IsDead() const
{
	return m_actor != nullptr && m_actor->stats.ValueOr(kHpStat, 1.0f) <= 0.0f;
}

HitResult ActorBody::ClassifyHit(const std::vector<HitInfo>& hits)
{
	if (IsDead() || m_actor == nullptr) return HitResult{}; // a body on the floor takes no more hits
	GameObject* hitBy = nullptr;
	bool hitByCounterMove = false;
	SwingSide hitBySwing = SwingSide::Straight;
	for (const HitInfo& info : hits)
	{
		if (IsAttackCollider(info.owner)) continue; // our own fists / knee
		const GameObject* other = info.collide->owner;
		IAttacker* otherAttacker = dynamic_cast<IAttacker*>(info.collide->owner);
		if (otherAttacker == nullptr || !otherAttacker->IsAttackCollider(info.collide)) continue;
		if (PassesThrough(m_colliders, m_def.colliders, info.owner, *otherAttacker)) continue;
		const uint32_t attackId = otherAttacker->GetAttackId();
		auto it = m_lastHitAttackId.find(other);
		if (it != m_lastHitAttackId.end() && it->second == attackId) continue;
		m_lastHitAttackId[other] = attackId;
		hitBy = info.collide->owner;
		hitBySwing = otherAttacker->CurrentSwing();
		hitByCounterMove = otherAttacker->IsCounterAttack();
	}
	HitResult result{};
	if (hitBy == nullptr) return result;
	result.attacker = hitBy;
	result.victim = this;
	if (m_hasReactions)
	{
		// which way the blow carries it, read here where the attacker stands and its attack runs: the reaction that
		// follows from the verdict leans this way, and the Director's push follows result.direction
		const DirectX::XMFLOAT3 push = HitReaction::Push(hitBy->transform->GetPosition(), transform->GetPosition(), hitBySwing, m_bodyReactions.sideSwingDegrees);
		m_lastBlow = { push, transform->GetRotation().y };
		m_hasBlow = true;
		result.direction = push;
	}
	const ActorRuntime::HitClass hitClass = m_actor->ClassifyHit(IncomingHit{ hitByCounterMove });
	result.type = HitTypeOf(hitClass.hitType);
	result.staggerable = hitClass.staggerable;
	static const wchar_t* kNames[] = { L"None", L"Normal", L"Absorbed", L"Counter", L"PerfectDodge" };
	Debug::Log(L"Actor " + Debug::ToWideString(m_actor->id.c_str()) + L": hit, " + kNames[(int)result.type] + L" (state " +
		Debug::ToWideString(StateName()) + L")\n");
	return result;
}

void ActorBody::SetCounterBoxes(const std::vector<BaseCollider*>& boxes, const std::vector<ColliderDef>& defs, bool on)
{
	for (size_t i = 0; i < defs.size() && i < boxes.size(); ++i)
	{
		const ColliderDef& def = defs[i];
		if (def.role != ColliderRole::Counter) continue;
		BaseCollider* box = boxes[i];
		box->SetEnable(on);
		if (!on) continue;
		SetRadius(box, def.radius);
		if (box->GetShape() == ColliderShape::Capsule) static_cast<CapsuleCollider*>(box)->SetHalfHeight(def.halfHeight);
		box->Update(0.0f);
	}
}

HitType ActorBody::HitTypeOf(const std::string& hitType)
{
	if (hitType == "Absorbed") return HitType::Absorbed;
	if (hitType == "PerfectDodge") return HitType::PerfectDodge;
	if (hitType == "Counter") return HitType::Counter;
	return HitType::Normal; // the loader allows only those three words, and "" when no rule held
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

// the target it chases (SetTarget), else its lock-on target
const GameObject* ActorBody::MotionTarget() const { return m_target != nullptr ? m_target : CurrentTarget(); }

TimelineFile::Bindings ActorBody::FileBindings()
{
	TimelineFile::Bindings bindings;
	bindings.animator = m_animator;
	for (size_t i = 0; i < m_def.colliders.size() && i < m_colliders.size(); ++i)
		if (m_def.colliders[i].role == ColliderRole::Attack) bindings.hitboxes.push_back({ m_def.colliders[i].id, m_colliders[i] });
	bindings.motions = this;
	bindings.vfx = [this](const std::string& effect, float offsetY, float scale)
		{
			if (m_vfx != nullptr) m_vfx->Play(effect, VfxLibrary::AtFeet(*this, offsetY, scale));
		};
	return bindings;
}

void ActorBody::BeginAttack(const std::string& tag, bool isCounter, SwingSide swing)
{
	m_attackBoxes.NewAttack();
	m_attackTag = tag;
	m_isCounter = isCounter;
	m_swing = swing;
}

std::optional<ActorBody::ColliderRole> ActorBody::RoleOf(const std::vector<BaseCollider*>& boxes, const std::vector<ColliderDef>& defs,
	const BaseCollider* collider)
{
	for (size_t i = 0; i < boxes.size() && i < defs.size(); ++i)
		if (boxes[i] == collider) return defs[i].role;
	return std::nullopt;
}

bool ActorBody::PassesThrough(const std::vector<BaseCollider*>& boxes, const std::vector<ColliderDef>& defs, const BaseCollider* collider,
	const IAttacker& attacker)
{
	return RoleOf(boxes, defs, collider) == ColliderRole::Counter && !attacker.IsCounterAttack();
}

bool ActorBody::IsAttackCollider(const BaseCollider* collider) const
{
	return RoleOf(m_colliders, m_def.colliders, collider) == ColliderRole::Attack;
}

float ActorBody::StrikeSide() const
{
	for (size_t i = 0; i < m_colliders.size(); ++i)
		if (m_def.colliders[i].strikeSide != 0.0f && m_colliders[i]->IsEnabled()) return m_def.colliders[i].strikeSide;
	return 0.0f;
}

bool ActorBody::StrikePoint(DirectX::XMFLOAT3& out) const
{
	// the collider its file marks as the strike point (the counter knee)
	for (size_t i = 0; i < m_colliders.size(); ++i)
		if (m_def.colliders[i].strikePoint) { out = m_colliders[i]->GetCenterPosition(); return true; }
	// none marked: the slam box while it is open (it holds both hands), else the attack box open now
	if (m_slamHitbox != nullptr && m_slamHitbox->IsEnabled()) { out = m_slamHitbox->GetCenterPosition(); return true; }
	for (const BaseCollider* box : m_attackBoxes.Boxes())
		if (box->IsEnabled()) { out = box->GetCenterPosition(); return true; }
	return false;
}

ActorStats* ActorBody::Stats() { return m_actor != nullptr ? &m_actor->stats : nullptr; }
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
	// its file's centre bone, else the first hurt collider (the torso)
	if (!m_def.centerBone.empty())
	{
		DirectX::XMFLOAT3 center;
		DirectX::XMStoreFloat3(&center, m_skeleton->GetBoneWorldTransform(m_def.centerBone).r[3]);
		return center;
	}
	for (size_t i = 0; i < m_colliders.size(); ++i)
		if (m_def.colliders[i].role == ColliderRole::Hurt) return m_colliders[i]->GetCenterPosition();
	return transform->GetPosition();
}
