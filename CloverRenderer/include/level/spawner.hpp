#pragma once

#include "core/ecs.hpp"
#include "core/editor_window.hpp"
#include <DirectXMath.h>
#include <core/common.hpp>
#include <functional>
#include <array>
#include "spawner_common.hpp"
#include "spawner_database.hpp"
#include <memory>
#include <gameplay/entity_database.hpp>

namespace clvr
{
	struct SpawnerComponent { int dataId; bool spawned = false; };

	using SpawnFn = std::function<Entity(const SpawnEntry&, DirectX::XMFLOAT2)>;
	class SpawnerSystem : public System, public EditorWindow
	{
	public:
		SpawnerSystem();
		~SpawnerSystem();
		void Update(float dt) override;
		void Inspect(float dt) override;

		json Save();
		void Load(const json&);

		int priority = 25;
		std::string title = "Spawner System";

		void SpawnForRoom(Entity roomEntity, DirectX::XMFLOAT2 spawnPosition);

	protected:
		void DrawContents() override;
		void SpawnerPanel();
		void EntityPanel();

	private:
		std::array<SpawnFn, 2> m_spawnFunctions;
		std::unique_ptr<SpawnerDatabase> m_spawnerDb;
		std::unique_ptr<EntityDatabase> m_entityDb;

		enum class Tab { Spawners, Entities } m_currentTab = Tab::Spawners;
	};

	Entity SpawnEnemy(const SpawnEntry& entry, DirectX::XMFLOAT2 position);
	Entity SpawnCollectible(const SpawnEntry& entry, DirectX::XMFLOAT2 position);
	const SpawnEntry& PickFromPool(const SpawnerData& data);
}