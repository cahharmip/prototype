#pragma once
#include "../../pch.h"

class BaseCollider;
class Collider;

struct HitInfo
{
	BaseCollider* owner;
	BaseCollider* collide;
	DirectX::XMFLOAT3 contactPoint;
	DirectX::XMFLOAT3 direction;
};

struct HitResult
{
	Collider* owner;
	Collider* collide;
	DirectX::XMFLOAT3 contactPoint;
	DirectX::XMFLOAT3 direction;
};