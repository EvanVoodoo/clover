#pragma once
#include <string>
#include <DirectXMath.h>
#include "level/common.hpp"
#include "core/serialization.hpp"

namespace clvr
{
	struct CollectibleDef
	{
		CollectibleDef() = default;
		std::string name = "Collectible";
		std::string texture = "";
		DirectX::XMFLOAT2 size{ CLVR_TILE_SIZE * 0.5f, CLVR_TILE_SIZE * 0.5f };
		float pickupRadius = CLVR_TILE_SIZE * 0.5f;
		std::string effect = ""; 
		float amount = 1.0f;
	};
	NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(CollectibleDef, name, texture, size, pickupRadius, effect, amount)
}