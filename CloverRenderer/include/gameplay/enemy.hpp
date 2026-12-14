#pragma once
#include <string>
#include <DirectXMath.h>
#include "level/common.hpp"
#include "core/serialization.hpp"

namespace clvr
{
	struct EnemyDef 
	{
		EnemyDef() = default;
		std::string name = "Enemy";
		std::string texture = "";               // asset path
		DirectX::XMFLOAT2 colliderHalfExtents{ 0.4f * CLVR_TILE_SIZE, 0.4f * CLVR_TILE_SIZE };
		float health = 3.0f;
		float speed = 2.0f;
		std::string ai = "";                    // e.g. "chaser", "shooter"
	};
	NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(EnemyDef, name, texture, colliderHalfExtents, health, speed, ai)

	struct EnemyComponent
	{
		EnemyComponent() = default;
		EnemyDef enemyDef;
	};
}