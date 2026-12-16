#include "level/spawner.hpp"
#include <core/engine.hpp>
#include <core/gizmo.hpp>
#include "level/common.hpp"
#include <iostream>
#include <core/imgui_helpers.hpp>
#include <algorithm>
#include <gameplay/health.hpp>
#include <physics/world_helpers.hpp>
#include <physics/collision_filters.hpp>
#include <rendering/renderer.hpp>

namespace clvr
{
	SpawnerSystem::SpawnerSystem() : EditorWindow("Entity Editor", ImGuiWindowFlags_MenuBar)
	{
		// register spawn functions for each kind of spawner
		m_spawnFunctions[static_cast<int>(SpawnKind::Enemy)] = &SpawnEnemy;
		m_spawnFunctions[static_cast<int>(SpawnKind::Collectible)] = &SpawnCollectible;
		
		std::string error;
		m_spawnerDb = std::make_shared<SpawnerDatabase>();
		m_spawnerDb->LoadFromFile(Engine.GetResourceManager()->GetPath(ResourceManager::Directory::Assets, "spawners/spawners.json"), error);
		if (!error.empty())
		{
			// create a new spawner database if it doesn't exist
			m_spawnerDb->SaveToFile(Engine.GetResourceManager()->GetPath(ResourceManager::Directory::Assets, "spawners/spawners.json"), error);
			error = "";
			if (!error.empty())
			{
				std::cerr << "Error creating new spawner database: " << error << std::endl;
			}
		}

		m_entityDb = std::make_shared<EntityDatabase>();
		m_entityDb->LoadFromFile(Engine.GetResourceManager()->GetPath(ResourceManager::Directory::Assets, "entities/entities.json"), error);
		error = "";
		if (!error.empty())
		{
			// create a new entity database if it doesn't exist
			m_entityDb->SaveToFile(Engine.GetResourceManager()->GetPath(ResourceManager::Directory::Assets, "entities/entities.json"), error);
			error = "";
			if (!error.empty())
			{
				std::cerr << "Error creating new entity database: " << error << std::endl;
			}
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
			if (transform.parent != roomEntity)
				continue; // only spawn for spawners that are children of the room entity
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

	void SpawnerSystem::SaveSpawnerDb()
	{
		std::string error;
		m_spawnerDb->SaveToFile(Engine.GetResourceManager()->GetPath(ResourceManager::Directory::Assets, "spawners/spawners.json"), error);
		if (!error.empty())
		{
			std::cerr << "Error saving spawner database: " << error << std::endl;
		}
	}

	void SpawnerSystem::SaveEntityDb()
	{
		std::string error;
		m_entityDb->SaveToFile(Engine.GetResourceManager()->GetPath(ResourceManager::Directory::Assets, "entities/entities.json"), error);
		if (!error.empty())
		{
			std::cerr << "Error saving entity database: " << error << std::endl;
		}
	}

	void SpawnerSystem::SpawnerPanel()
	{
		if (m_currentSpawnerDataDirty)
		{
			SaveSpawnerDb();
			m_currentSpawnerDataDirty = false;
		}

		std::vector<SpawnerData> spawnerList = m_spawnerDb->All();
		static ImGuiSelectionBasicStorage selection;

		ImGui::SeparatorText("Spawners");

		// two panels, one for the list of spawners, one for the details of the selected spawner
		// first panel, child window for the list of spawners and buttons to add/remove spawners, takes up 1/3 of the width
		ImGui::BeginChild("SpawnerList", ImVec2(ImGui::GetContentRegionAvail().x * 0.3f, 0), true);
		if (ImGui::Button("Add Spawner"))
		{
			int newId = m_spawnerDb->Add(SpawnerData{ "New Spawner", SpawnKind::Enemy, {} });
			if (newId != -1)
			{
				m_currentSpawnerData = m_spawnerDb->GetMutable(newId);
			}
			SaveSpawnerDb();
		}

		if (ImGui::Button("Remove Spawner"))
		{
			std::vector<int> selectedIndices = GetSelectedIndices(selection, static_cast<int>(spawnerList.size()));
			std::reverse(selectedIndices.begin(), selectedIndices.end()); // remove from the end to avoid invalidating indices
			for (int index : selectedIndices)
			{
				if (m_spawnerDb->Remove(index))
				{
					if (m_currentSpawnerData == m_spawnerDb->GetMutable(index))
					{
						m_currentSpawnerData = nullptr;
					}
				}
			}
			selection.Clear();
			m_currentSpawnerData = nullptr;
			SaveSpawnerDb();
		}

		bool entitySelected = m_currentSpawnerData != nullptr;
		ToggleableButton("Duplicate Spawner", entitySelected, [&]()
			{
				SpawnerData newData = *m_currentSpawnerData;
				newData.name += "_copy";
				int newId = m_spawnerDb->Add(newData);
				if (newId != -1)
				{
					m_currentSpawnerData = m_spawnerDb->GetMutable(newId);
				}
				SaveSpawnerDb();
			});

		const auto result = MultiSelectList(
			static_cast<int>(spawnerList.size()),
			selection,
			[&](int index) { return spawnerList[index].name.c_str(); },
			[&]() {}
		);

		if (result.focusedIndex >= 0 && result.focusedSelected)
		{
			m_currentSpawnerData = m_spawnerDb->GetMutable(result.focusedIndex);
		}
		else
		{
			ForFirstSelected(
				selection, 
				static_cast<int>(spawnerList.size()),
				[&](int index)
				{
					m_currentSpawnerData = m_spawnerDb->GetMutable(index);
				});
		}

		ImGui::EndChild();

		ImGui::SameLine();

		// second panel, child window for the details of the selected spawner, takes up 2/3 of the width
		ImGui::BeginChild("SpawnerDetails", ImVec2(ImGui::GetContentRegionAvail().x, 0), true);
		if (m_currentSpawnerData)
		{
			const int id = m_spawnerDb->FindId(m_currentSpawnerData->name);

			// Reload the edit buffer when a different spawner is selected
			if (m_nameEditForId != id)
			{
				m_nameEdit = m_currentSpawnerData->name;
				m_nameEditForId = id;
			}

			char buf[128];
			strncpy_s(buf, m_nameEdit.c_str(), _TRUNCATE);

			const bool taken = m_nameEdit != m_currentSpawnerData->name
				&& m_spawnerDb->FindId(m_nameEdit) >= 0;

			if (taken)
				ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(230, 90, 90, 255));
			if (ImGui::InputText("Name", buf, sizeof(buf)))
				m_nameEdit = buf;                          // only edits the buffer
			if (taken)
				ImGui::PopStyleColor();

			// Apply the rename once, when the user finishes editing
			if (ImGui::IsItemDeactivatedAfterEdit())
			{
				const std::string oldName = m_currentSpawnerData->name;

				if (!m_nameEdit.empty() && m_nameEdit != oldName && m_spawnerDb->Rename(id, m_nameEdit))
				{
					m_currentSpawnerDataDirty = true;
				}
				else
				{
					m_nameEdit = oldName;   // empty, unchanged or taken: revert
				}
			}

			if (ImGui::BeginCombo("Kind", m_currentSpawnerData->kind == SpawnKind::Enemy ? "Enemy" : "Collectible"))
			{
				if (ImGui::Selectable("Enemy", m_currentSpawnerData->kind == SpawnKind::Enemy))
				{
					m_currentSpawnerData->kind = SpawnKind::Enemy;
					m_currentSpawnerDataDirty = true;
				}
				if (ImGui::Selectable("Collectible", m_currentSpawnerData->kind == SpawnKind::Collectible))
				{
					m_currentSpawnerData->kind = SpawnKind::Collectible;
					m_currentSpawnerDataDirty = true;
				}
				ImGui::EndCombo();
			}
			if (ImGui::Button("Add Pool Entry"))
			{
				// Add a new pool entry based on the kind of spawner
				// in a popup, show a list of enemies or collectibles to choose from
				m_addPoolEntryPopup = true;
			}

			ModalPopup("Add Pool Entry", m_addPoolEntryPopup, ImGuiHelpers::POPUP_WINDOW_SIZE, [&] {
				if (m_currentSpawnerData->kind == SpawnKind::Enemy)
				{
					// Pick an enemy from the entity database to add to the pool
					const auto& enemies = m_entityDb->AllEnemies();
					for (const auto& enemy : enemies)
					{
						if (ImGui::Selectable(enemy.name.c_str()))
						{
							m_currentSpawnerData->pool.push_back(SpawnEntry{ enemy.name, 1.0f });
							m_currentSpawnerDataDirty = true;
							m_addPoolEntryPopup = false;
							ImGui::CloseCurrentPopup();
						}
					}
				}
				else if (m_currentSpawnerData->kind == SpawnKind::Collectible)
				{
					const auto& collectibles = m_entityDb->AllCollectibles();
					for (const auto& collectible : collectibles)
					{
						if (ImGui::Selectable(collectible.name.c_str()))
						{
							m_currentSpawnerData->pool.push_back(SpawnEntry{ collectible.name, 1.0f });
							m_currentSpawnerDataDirty = true;
							m_addPoolEntryPopup = false;
							ImGui::CloseCurrentPopup();
						}
					}
				}
			});
			// list the pool entries with their weights, allow editing weights and removing entries
			for (size_t i = 0; i < m_currentSpawnerData->pool.size(); ++i)
			{
				auto& entry = m_currentSpawnerData->pool[i];
				ImGui::PushID(static_cast<int>(i));
				ImGui::Text("%s", entry.prefab.c_str());
				ImGui::SameLine();
				if (ImGui::DragFloat("Weight", &entry.weight, 0.1f, 0.0f, 100.0f, "%.1f"))
				{
					m_currentSpawnerDataDirty = true;
				}
				ImGui::SameLine();
				if (ImGui::Button("Remove"))
				{
					m_currentSpawnerData->pool.erase(m_currentSpawnerData->pool.begin() + i);
					m_currentSpawnerDataDirty = true;
					--i; // adjust index since we removed an entry
				}
				ImGui::PopID();
			}
		}
		else
		{
			ImGui::Text("Select a spawner to edit its details.");
		}
		ImGui::EndChild();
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
				EnemyTab();
				ImGui::EndTabItem();
			}
			if (ImGui::BeginTabItem("Collectibles"))
			{
				CollectibleTab();
				ImGui::EndTabItem();
			}
			ImGui::EndTabBar();
		}
	}

	void SpawnerSystem::EnemyTab()
	{
		std::vector<EnemyDef> enemies = m_entityDb->AllEnemies();
		static ImGuiSelectionBasicStorage selection;

		ImGui::BeginChild("EnemyList", ImVec2(ImGui::GetContentRegionAvail().x * 0.3f, 0), true);
		if (ImGui::Button("Add Enemy"))
		{
			EnemyDef newEnemy;
			int newId = m_entityDb->RegisterEnemy(newEnemy);
			if (newId != -1)
			{
				m_currentEnemyDef = m_entityDb->GetMutableEnemy(newId);
			}
			SaveEntityDb();
		}

		if (ImGui::Button("Remove Enemy"))
		{
			std::vector<int> selectedIndices = GetSelectedIndices(selection, static_cast<int>(enemies.size()));
			std::reverse(selectedIndices.begin(), selectedIndices.end()); // remove from the end to avoid invalidating indices
			for (int index : selectedIndices)
			{
				if (m_entityDb->UnregisterEnemy(index))
				{
					if (m_currentEnemyDef == m_entityDb->GetMutableEnemy(index))
					{
						m_currentEnemyDef = nullptr;
					}
				}
			}
			selection.Clear();
			m_currentEnemyDef = nullptr;
			SaveEntityDb();
		}

		bool entitySelected = m_currentEnemyDef != nullptr;
		ToggleableButton("Duplicate Enemy", entitySelected, [&]()
			{
				EnemyDef newEnemy = *m_currentEnemyDef;
				newEnemy.name += "_copy";
				int newId = m_entityDb->RegisterEnemy(newEnemy);
				if (newId != -1)
				{
					m_currentEnemyDef = m_entityDb->GetMutableEnemy(newId);
				}
			});


		const auto result = MultiSelectList(
			static_cast<int>(enemies.size()),
			selection,
			[&](int index) { return enemies[index].name.c_str(); },
			[&]() {}
		);

		if (result.focusedIndex >= 0 && result.focusedSelected)
		{
			m_currentEnemyDef = m_entityDb->GetMutableEnemy(result.focusedIndex);
		}
		else
		{
			ForFirstSelected(
				selection,
				static_cast<int>(enemies.size()),
				[&](int index)
				{
					m_currentEnemyDef = m_entityDb->GetMutableEnemy(index);
				});
		}
		ImGui::EndChild();

		ImGui::SameLine();

		ImGui::BeginChild("EnemyDetails", ImVec2(ImGui::GetContentRegionAvail().x, 0), true);
		if (m_currentEnemyDef)
		{
			m_currentEnemyDefDirty |= ImGui::InputText("Name", &m_currentEnemyDef->name[0], m_currentEnemyDef->name.length() + 1);
			m_currentEnemyDefDirty |= ImGui::DragFloat("Health", &m_currentEnemyDef->health, 0.1f, 0.0f, 10000.0f, "%.1f");
			m_currentEnemyDefDirty |= ImGui::DragFloat("Speed", &m_currentEnemyDef->speed, 0.1f, 0.0f, 100.0f, "%.1f");
			
			if (ImGui::BeginCombo("Collider Shape", m_currentEnemyDef->colliderShape == ColliderShape::Box ? "Box" : "Circle"))
			{
				if (ImGui::Selectable("Box", m_currentEnemyDef->colliderShape == ColliderShape::Box))
				{
					m_currentEnemyDef->colliderShape = ColliderShape::Box;
					m_currentCollectibleDefDirty = true;
				}
				if (ImGui::Selectable("Circle", m_currentEnemyDef->colliderShape == ColliderShape::Circle))
				{
					m_currentEnemyDef->colliderShape = ColliderShape::Circle;
					m_currentCollectibleDefDirty = true;
				}
				ImGui::EndCombo();
			}

			ToggleableWrapper(m_currentEnemyDef->colliderShape == ColliderShape::Box, [&]()
				{
					m_currentEnemyDefDirty |= ImGui::DragFloat2("Collider Half Extents", &(m_currentEnemyDef->colliderHalfExtents.x), 0.1f, 0.0f, 100.0f, "%.1f");
				}
			);

			ToggleableWrapper(m_currentEnemyDef->colliderShape == ColliderShape::Circle, [&]()
				{
					m_currentEnemyDefDirty |= ImGui::DragFloat("Collider Radius", &(m_currentEnemyDef->colliderRadius), 0.1f, 0.0f, 100.0f, "%.1f");
				}
			);

			// TODO: Implement sprite picker

			m_currentEnemyDefDirty |= ImGui::DragFloat2("Sprite Size", &(m_currentEnemyDef->spriteSize.x), 0.1f, 0.0f, 1000.0f);
			m_currentEnemyDefDirty |= ImGui::ColorEdit4("Sprite Color", &(m_currentEnemyDef->spriteColor.x));
			
			// enemy AI type selection, texture selection, etc. can be added here
		}
		else
		{
			ImGui::Text("Select an enemy to edit its details.");
		}
		ImGui::EndChild();

		if (m_currentEnemyDefDirty)
		{
			SaveEntityDb();
			m_currentEnemyDefDirty = false;
		}
	}

	void SpawnerSystem::CollectibleTab()
	{
		// same as EnemyTab but for collectibles
		std::vector<CollectibleDef> collectibles = m_entityDb->AllCollectibles();
		static ImGuiSelectionBasicStorage selection;

		ImGui::BeginChild("CollectibleList", ImVec2(ImGui::GetContentRegionAvail().x * 0.3f, 0), true);
		if (ImGui::Button("Add Collectible"))
		{
			CollectibleDef newCollectible;
			int newId = m_entityDb->RegisterCollectible(newCollectible);
			if (newId != -1)
			{
				m_currentCollectibleDef = m_entityDb->GetMutableCollectible(newId);
			}
			SaveEntityDb();
		}

		if (ImGui::Button("Remove Collectible"))
		{
			std::vector<int> selectedIndices = GetSelectedIndices(selection, static_cast<int>(collectibles.size()));
			std::reverse(selectedIndices.begin(), selectedIndices.end()); // remove from the end to avoid invalidating indices
			for (int index : selectedIndices)
			{
				if (m_entityDb->UnregisterCollectible(index))
				{
					if (m_currentCollectibleDef == m_entityDb->GetMutableCollectible(index))
					{
						m_currentCollectibleDef = nullptr;
					}
				}
			}
			selection.Clear();
			m_currentCollectibleDef = nullptr;
			SaveEntityDb();
		}

		bool entitySelected = m_currentCollectibleDef != nullptr;
		ToggleableButton("Duplicate Collectible", entitySelected, [&]()
			{
				CollectibleDef newCollectible = *m_currentCollectibleDef;
				newCollectible.name += "_copy";
				int newId = m_entityDb->RegisterCollectible(newCollectible);
				if (newId != -1)
				{
					m_currentCollectibleDef = m_entityDb->GetMutableCollectible(newId);
				}
			}
		);

		const auto result = MultiSelectList(
			static_cast<int>(collectibles.size()),
			selection,
			[&](int index) { return collectibles[index].name.c_str(); },
			[&]() {}
		);

		if (result.focusedIndex >= 0 && result.focusedSelected)
		{
			m_currentEnemyDef = m_entityDb->GetMutableEnemy(result.focusedIndex);
		}
		else
		{
			ForFirstSelected(
				selection,
				static_cast<int>(collectibles.size()),
				[&](int index)
				{
					m_currentCollectibleDef = m_entityDb->GetMutableCollectible(index);
				});
		}
		ImGui::EndChild();

		ImGui::SameLine();

		ImGui::BeginChild("CollectibleDetails", ImVec2(ImGui::GetContentRegionAvail().x, 0), true);
		if (m_currentCollectibleDef)
		{
			m_currentCollectibleDefDirty |= ImGui::InputText("Name", &m_currentCollectibleDef->name[0], m_currentCollectibleDef->name.length() + 1);
			m_currentCollectibleDefDirty |= ImGui::DragFloat2("Size", &(m_currentCollectibleDef->size.x), 0.1f, 0.0f, 100.0f, "%.1f");
			m_currentCollectibleDefDirty |= ImGui::DragFloat("Pickup Radius", &m_currentCollectibleDef->pickupRadius, 0.1f, 0.0f, 100.0f, "%.1f");
			m_currentCollectibleDefDirty |= ImGui::DragFloat("Value", &m_currentCollectibleDef->amount, 0.1f, 0.0f, 10000.0f, "%.1f");

			// texture selection, effect selection, etc. can be added here
		}
		else
		{
			ImGui::Text("Select a collectible to edit its details.");
		}
		ImGui::EndChild();

		if (m_currentCollectibleDefDirty)
		{
			SaveEntityDb();
			m_currentCollectibleDefDirty = false;
		}
	}

	Entity SpawnEnemy(const SpawnEntry& entry, DirectX::XMFLOAT2 position)
	{
		using Dir = ResourceManager::Directory;

		auto& ecs = Engine.GetECSRef();
		Entity e = ecs.CreateEntity();

		const EnemyDef* def = Engine.GetECS()->GetSystem<SpawnerSystem>().GetEntityDb()->GetEnemy(entry.prefab);

		HealthComponent& damage = ecs.CreateComponent<HealthComponent>(e);
		EnemyComponent& enemy = ecs.CreateComponent<EnemyComponent>(e);
		enemy.enemyDef = *def;

		auto& t = ecs.CreateComponent<Transform>(e);
		t.position = position;
		t.name = "Enemy_" + entry.prefab;

		// TODO: Implement sprite picker and load the sprite from the entity database instead of using a placeholder
		Renderer& renderer = ecs.GetSystem<Renderer>();
		Sprite s = Sprite("textures/white.jpg"); // def.texture
		s.position = t.GetWorldPosition();
		s.size = def->spriteSize;
		s.color = def->spriteColor;
		s.uvRect = renderer.GetAtlasRegion(Dir::SharedAssets, s.textureName).uvRect;
		s.layer = renderer.FindOrCreateSpriteLayer(0);
		s.isOccluder = false;
		ecs.CreateComponent<SpriteComponent>(e, s);

		if (def->colliderShape == ColliderShape::Box)
			CreateBoxCollider(ecs.GetSystem<World>(), e, def->colliderHalfExtents.x, def->colliderHalfExtents.y, CollisionFilters::CC::Enemy, b2_dynamicBody);
		else if (def->colliderShape == ColliderShape::Circle)
			CreateCircleCollider(ecs.GetSystem<World>(), e, def->colliderRadius, CollisionFilters::CC::Enemy, b2_dynamicBody);

		// AI... built from entry.prefab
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
	void SpawnerComponent::Inspect()
	{
		if (ImGui::CollapsingHeader("Spawner Component", ImGuiTreeNodeFlags_DefaultOpen))
		{
			ImGui::Text("Kind: %s", kind == SpawnKind::Enemy ? "Enemy" : "Collectible");
			ImGui::Text("Data ID: %d", dataId);
			ImGui::Text("Spawned: %s", spawned ? "Yes" : "No");
		}
	}
}