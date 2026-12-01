#pragma once
#include <vector>
#include <string>

namespace clvr
{
	enum class SpawnKind { Enemy, Collectible };

	struct SpawnEntry
	{
		std::string prefab;
		float weight = 1.0f;
	};

	struct SpawnerData
	{
		std::string name;
		SpawnKind kind = SpawnKind::Enemy;
		std::vector<SpawnEntry> pool;
	};
}