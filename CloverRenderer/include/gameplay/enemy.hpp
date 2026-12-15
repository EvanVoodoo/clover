#pragma once
#include <string>
#include <DirectXMath.h>
#include "level/common.hpp"
#include "core/serialization.hpp"
#include "physics/common.hpp"

namespace clvr
{
	struct EnemyDef 
	{
		EnemyDef() = default;
		std::string name = "Enemy";
		std::string texture = "";               // asset path
		ColliderShape colliderShape = ColliderShape::Box;
		DirectX::XMFLOAT2 colliderHalfExtents{ 0.4f * CLVR_TILE_SIZE, 0.4f * CLVR_TILE_SIZE };
		float colliderRadius = CLVR_TILE_SIZE;
		float health = 3.0f;
		float speed = 2.0f;
		std::string ai = "";                    // e.g. "chaser", "shooter"
		DirectX::XMFLOAT2 spriteSize = { 2 * CLVR_TILE_SIZE, 2 * CLVR_TILE_SIZE };
		DirectX::XMFLOAT4 spriteColor = { 1.0f, 1.0f, 1.0f, 1.0f };
	};
	NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(EnemyDef, name, texture, colliderShape, colliderHalfExtents, colliderRadius, health, speed, ai, spriteSize, spriteColor)

	struct EnemyComponent
	{
		EnemyComponent() = default;
		EnemyDef enemyDef;
	};
}