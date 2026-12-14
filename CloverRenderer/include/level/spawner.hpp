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
	struct SpawnerComponent { 
		void Inspect();
		SpawnKind kind;
		int dataId; 
		bool spawned = false; 
	};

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

		std::shared_ptr<SpawnerDatabase> GetSpawnerDb() { return m_spawnerDb; }
		std::shared_ptr<EntityDatabase> GetEntityDb() { return m_entityDb; }

		void SpawnForRoom(Entity roomEntity, DirectX::XMFLOAT2 spawnPosition);

	protected:
		void DrawContents() override;
		void SaveSpawnerDb();
		void SaveEntityDb();
		void SpawnerPanel();
		void EntityPanel();
		void EnemyTab();
		void CollectibleTab();

	private:
		std::array<SpawnFn, 2> m_spawnFunctions;
		std::shared_ptr<SpawnerDatabase> m_spawnerDb;
		std::shared_ptr<EntityDatabase> m_entityDb;

		std::string m_nameEdit;
		int m_nameEditForId = -1;

		bool m_addPoolEntryPopup = false;
		enum class Tab { Spawners, Entities } m_currentTab = Tab::Spawners;
		SpawnerData* m_currentSpawnerData = nullptr;
		bool m_currentSpawnerDataDirty = false;

		EnemyDef* m_currentEnemyDef = nullptr;
		bool m_currentEnemyDefDirty = false;

		CollectibleDef* m_currentCollectibleDef = nullptr;
		bool m_currentCollectibleDefDirty = false;
	};

	Entity SpawnEnemy(const SpawnEntry& entry, DirectX::XMFLOAT2 position);
	Entity SpawnCollectible(const SpawnEntry& entry, DirectX::XMFLOAT2 position);
	const SpawnEntry& PickFromPool(const SpawnerData& data);
}