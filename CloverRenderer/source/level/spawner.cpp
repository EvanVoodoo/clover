#include "level/spawner.hpp"
#include <core/engine.hpp>
#include <core/gizmo.hpp>
#include "level/common.hpp"
#include <iostream>

namespace clvr
{
	SpawnerSystem::SpawnerSystem() : EditorWindow("Spawner System", ImGuiWindowFlags_MenuBar)
	{
		// register spawn functions for each kind of spawner
		m_spawnFunctions[static_cast<int>(SpawnKind::Enemy)] = &SpawnEnemy;
		m_spawnFunctions[static_cast<int>(SpawnKind::Collectible)] = &SpawnCollectible;
		
		std::string error;
		m_spawnerDb = std::make_unique<SpawnerDatabase>();
		m_spawnerDb->LoadFromFile(Engine.GetResourceManager()->GetPath(ResourceManager::Directory::Assets, "spawners/spawners.json"), error);
		if (!error.empty())
		{
			// create a new spawner database if it doesn't exist
			m_spawnerDb->SaveToFile(Engine.GetResourceManager()->GetPath(ResourceManager::Directory::Assets, "spawners/spawners.json"), error);
		}

		m_entityDb = std::make_unique<EntityDatabase>();
		m_entityDb->LoadFromFile(Engine.GetResourceManager()->GetPath(ResourceManager::Directory::Assets, "entities/entities.json"), error);
		if (!error.empty())
		{
			// create a new entity database if it doesn't exist
			m_entityDb->SaveToFile(Engine.GetResourceManager()->GetPath(ResourceManager::Directory::Assets, "entities/entities.json"), error);
		}

		priority = 25;
		title = Title();
		Open();
	}

	SpawnerSystem::~SpawnerSystem()
	{
		m_spawnerDb.reset();
	}

	void SpawnerSystem::Update(float dt)
	{}

	void SpawnerSystem::Inspect(float dt)
	{
		DrawWindow();
	}

	json SpawnerSystem::Save()
	{
		return json();
	}

	void SpawnerSystem::Load(const json&)
	{
		
	}

	void SpawnerSystem::SpawnForRoom(Entity roomEntity, DirectX::XMFLOAT2 spawnPosition)
	{
		auto& registry = Engine.GetECSRef().GetRegistry();

		struct Request { const SpawnerData* data; DirectX::XMFLOAT2 pos; Entity spawner; };
		std::vector<Request> requests;

		for (auto [e, spawner, transform] : registry.view<SpawnerComponent, Transform>().each())
		{
			const SpawnerData* data = m_spawnerDb->Get(spawner.dataId);
			if (!data) continue;
			if (data->kind == SpawnKind::Collectible && spawner.spawned) continue;
			requests.push_back({ data, transform.position, e });
		}

		for (const auto& r : requests)
		{
			const SpawnEntry& pick = PickFromPool(*r.data);
			Entity spawned = m_spawnFunctions[static_cast<size_t>(r.data->kind)](pick, r.pos);
			registry.get<Transform>(spawned).SetParent(roomEntity, spawned);
			registry.get<SpawnerComponent>(r.spawner).spawned = true;
		}
	}

	void SpawnerSystem::DrawContents()
	{
		// Two panels, one for spawners, one for entities
		// toggle between them with items in the window's menu bar
		if (ImGui::BeginMenuBar())
		{
			if (ImGui::BeginMenu("View"))
			{
				if (ImGui::MenuItem("Spawners", nullptr, m_currentTab == Tab::Spawners))
				{
					m_currentTab = Tab::Spawners;
				}
				if (ImGui::MenuItem("Entities", nullptr, m_currentTab == Tab::Entities))
				{
					m_currentTab = Tab::Entities;
				}
				ImGui::EndMenu();
			}
			ImGui::EndMenuBar();
		}

		switch (m_currentTab)
		{
		case Tab::Spawners:
			SpawnerPanel();
			break;
		case Tab::Entities:
			EntityPanel();
			break;
		default:
			break;
		}
	}

	void SpawnerSystem::SpawnerPanel()
	{
		ImGui::SeparatorText("Spawners");
		// list all spawners in the database
		for (const auto& spawner : m_spawnerDb->All())
		{
			ImGui::Text("Spawner: %s", spawner.name.c_str());
		}
	}

	void SpawnerSystem::EntityPanel()
	{
		ImGui::SeparatorText("Entities");
		// list all entities in the database
		// split into enemies and collectibles with tabs
		if (ImGui::BeginTabBar("EntityTabs"))
		{
			if (ImGui::BeginTabItem("Enemies"))
			{
				for (const auto& enemy : m_entityDb->AllEnemies())
				{
					ImGui::Text("Enemy: %s", enemy.name.c_str());
				}
				ImGui::EndTabItem();
			}
			if (ImGui::BeginTabItem("Collectibles"))
			{
				for (const auto& collectible : m_entityDb->AllCollectibles())
				{
					ImGui::Text("Collectible: %s", collectible.name.c_str());
				}
				ImGui::EndTabItem();
			}
			ImGui::EndTabBar();
		}
	}

	Entity SpawnEnemy(const SpawnEntry& entry, DirectX::XMFLOAT2 position)
	{
		auto& ecs = Engine.GetECSRef();
		Entity e = ecs.CreateEntity();

		auto& t = ecs.CreateComponent<Transform>(e);
		t.position = position;
		t.name = "Enemy_" + entry.prefab;

		// sprite, RigidBody, BoxCollider, health, AI... built from entry.prefab
		return e;
	}
	Entity SpawnCollectible(const SpawnEntry& entry, DirectX::XMFLOAT2 position)
	{
		auto& ecs = Engine.GetECSRef();
		Entity e = ecs.CreateEntity();

		auto& t = ecs.CreateComponent<Transform>(e);
		t.position = position;
		t.name = "Collectible_" + entry.prefab;

		// sprite, sensor collider, pickup component...
		return e;
	}
	const SpawnEntry& PickFromPool(const SpawnerData& data)
	{
		float totalWeight = 0.0f;
		for (const auto& entry : data.pool)
			totalWeight += entry.weight;

		std::uniform_real_distribution<float> dist(0.0f, totalWeight);
		float randomValue = dist(LayoutRNG::m_rng);

		float currentWeight = 0.0f;
		for (const auto& entry : data.pool)
		{
			currentWeight += entry.weight;
			if (randomValue <= currentWeight)
			{
				return entry;
			}
		}
		throw std::runtime_error("No entry found in the pool");
	}
}