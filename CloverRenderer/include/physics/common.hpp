#pragma once
#include "core/serialization.hpp"

namespace clvr
{
	enum class ColliderShape
	{
		Box = 0,
		Circle
	};

	NLOHMANN_JSON_SERIALIZE_ENUM(ColliderShape,
	{
		{ ColliderShape::Box, "box" },
		{ ColliderShape::Circle, "circle" }
	})
}