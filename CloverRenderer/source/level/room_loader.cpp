#include "level/room_loader.hpp"
#include "level/room_serialization.hpp"
#include <core/common.hpp>
#include <core/engine.hpp>
#include <core/transform.hpp>
#include <DirectXMath.h>
#include <filesystem>
#include <imgui.h>
#include <iostream>
#include <level/backdrop.hpp>
#include <level/common.hpp>
#include <level/room.hpp>
#include <level/tile.hpp>
#include <memory>
#include <physics/collision_filters.hpp>
#include <physics/physics_components.hpp>
#include <rendering/render_components.hpp>
#include <rendering/renderer.hpp>
#include <resources/resource_manager.hpp>
#include <string>
#include <types.h>
#include <utility>
#include <vector>
#include <random>
#include <physics/sensor_component.hpp>
#include <physics/world.hpp>
#include <physics/world_helpers.hpp>
#include <level/door_sensor_command.hpp>
#include <level/spawner_common.hpp>
#include <level/spawner.hpp>

namespace clvr {
	RoomLoader::RoomLoader() 
	{
		priority = 20; // has to run before the Dungeon system, which is priority 25
	}
	RoomLoader::~RoomLoader() {}

	void RoomLoader::Update(float)
	{
	}

	void RoomLoader::Render()
	{}

	void RoomLoader::Inspect(float)
	{
		/*auto rm = Engine.GetResourceManager();

		if (m_roomListDirty)
		{
			m_roomFileNames.clear();
			for (const auto& file : rm->GetFilesInDirectory(ResourceManager::Directory::Assets, "rooms", ".json"))
				m_roomFileNames.push_back(file.name);
			m_roomListDirty = false;
			if (m_selectedRoom >= static_cast<int>(m_roomFileNames.size()))
				m_selectedRoom = -1;
		}

		const char* preview = m_selectedRoom >= 0 ? m_roomFileNames[m_selectedRoom].c_str() : "Select a room...";
		if (ImGui::BeginCombo("Room", preview))
		{
			for (int i = 0; i < static_cast<int>(m_roomFileNames.size()); ++i)
			{
				const bool selected = (i == m_selectedRoom);
				if (ImGui::Selectable(m_roomFileNames[i].c_str(), selected))
					m_selectedRoom = i;
				if (selected)
					ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		if (ImGui::Button("Refresh"))
			m_roomListDirty = true;

		ImGui::DragFloat2("Position", m_testPos);
		ImGui::InputFloat("Tile size", &m_testTileSize);
		ImGui::InputInt("Base sprite layer", &m_testBaseLayer);

		ImGui::BeginDisabled(m_selectedRoom < 0);
		if (ImGui::Button("Spawn room"))
		{
			const auto tilesPath = rm->GetPath(ResourceManager::Directory::Assets, "tiles/tiles.json");
			auto tileDb = rm->Load<TileDatabase>(tilesPath.c_str());
			const auto backdropPath = rm->GetPath(ResourceManager::Directory::Assets, "backdrops/backdrops.json");
			auto backdropDb = rm->Load<BackdropDatabase>(backdropPath.c_str());

			Entity root{};
			if (!SpawnRoom(rm->GetPath(ResourceManager::Directory::Assets, std::string("rooms/" + m_roomFileNames[m_selectedRoom])),
						   tileDb, backdropDb, { m_testPos[0], m_testPos[1] }, m_testTileSize,
						   static_cast<unsigned int>(m_testBaseLayer), root))
			{
				std::cerr << "Test spawn failed for " << m_roomFileNames[m_selectedRoom] << '\n';
			}
		}
		ImGui::EndDisabled();*/
	}

	void RoomLoader::OnPlayStart()
	{
		auto rm = Engine.GetResourceManager();
		const auto tilesPath = rm->GetPath(ResourceManager::Directory::Assets, "tiles/tiles.json");
		auto tileDb = rm->Load<TileDatabase>(tilesPath.c_str());
		tileDb->RefreshSprites();
		
		const auto backdropPath = rm->GetPath(ResourceManager::Directory::Assets, "backdrops/backdrops.json");
		auto backdropDb = rm->Load<BackdropDatabase>(backdropPath.c_str());
		backdropDb->Sprites().Refresh();

		ReloadAllRooms();
	}

	std::vector<RoomData> RoomLoader::ReloadAllRooms()
	{
		m_rooms.clear();

		auto rm = Engine.GetResourceManager();
		auto roomFiles = rm->GetFilesInDirectory(ResourceManager::Directory::Assets, "rooms", ".json");
		
		// Same order every run, so a seed always maps to the same room
		std::sort(roomFiles.begin(), roomFiles.end(),
				  [](const FileInfo& a, const FileInfo& b) { return a.name < b.name; });

		auto tileDb = rm->Load<TileDatabase>(
			rm->GetPath(ResourceManager::Directory::Assets, "tiles/tiles.json").c_str());

		for (const auto& file : roomFiles) {
			RoomData room;
			std::string error;
			if (!LoadRoomFromFile(file.path, *tileDb, room, error))
			{
				std::cerr << "Skipping " << file.name << ": " << error << '\n';
				continue;
			}

			room.id = static_cast<int>(m_rooms.size());   // index into the returned vector
			m_rooms.push_back(std::move(room));
		}

		return m_rooms;
	}

	bool RoomLoader::AssignRandomRoom(DungeonCell& room)
	{
		std::vector<int> validRoomIds;
		std::vector<int> fallbackRoomIds;

		// First, filter the rooms based on the criteria
		for (const auto& r : m_rooms) {
			// collect fallback rooms separately; slight optimization to avoid checking for fallback rooms again
			if (r.type == RoomType::Fallback) {
				fallbackRoomIds.push_back(r.id);
				continue;
			}

			if ((r.doors & room.connections) != room.connections) continue; // skip if the room doesn't have all required doors
			if (r.type != room.type) continue;

			// ... add any other criteria checks here if needed, like difficulty level, etc.

			validRoomIds.push_back(r.id);
		}

		// Then, if there are valid rooms, select one at random using a seeded random number generator
		if (validRoomIds.empty()) {
			// Use a fallback room if no valid rooms are found
			if (!fallbackRoomIds.empty()) {
				std::uniform_int_distribution<int> dist(0, static_cast<int>(fallbackRoomIds.size()) - 1);
				room.roomDataIndex = fallbackRoomIds[dist(LayoutRNG::m_rng)];
				return true;
			}
			return false; // no fallback room found
		}
		else {
			// Use a seeded random number generator to select a room
			std::uniform_int_distribution<int> dist(0, static_cast<int>(validRoomIds.size()) - 1);
			room.roomDataIndex = validRoomIds[dist(LayoutRNG::m_rng)];
			return true;
		}
	}

	void RoomLoader::SpawnDoor(Entity root, XMFLOAT2 halfExtents, DoorType door, const RoomData& roomData, const RuntimeState& roomState)
	{
		auto ecs = Engine.GetECS();
		Entity doorEntity = ecs->CreateEntity();

		Transform& doorTransform = ecs->CreateComponent<Transform>(doorEntity);
		doorTransform.SetParent(root, doorEntity);
		
		SensorComponent& doorSensor = CreateBoxSensor(ecs->GetSystem<World>(), doorEntity, halfExtents.x, halfExtents.y, CollisionFilters::CC::Door);
		DoorSensorCommand& dSC = doorSensor.AddCommand<DoorSensorCommand>();

		DoorComponent& doorComp = ecs->CreateComponent<DoorComponent>(doorEntity);

		// Determine if the door should be locked or unlocked based on the room's runtime state. For now, default to unlocked.
		bool closed = true;
		closed = !roomState.isCleared; // if the room is cleared, the door should be open (not closed)

		if (closed)
		{
			// The wall segments overlap the 2-tile gap, leaving about 1.15 tiles open,
			// so make the blocker slightly wider than the sensor to seal it.
			const bool horizontal = (door == DoorType::North || door == DoorType::South);
			const float along = halfExtents.x * 1.2f;
			SpawnDoorBlocker(doorEntity, horizontal ? XMFLOAT2{ along, CLVR_TILE_SIZE * 0.75f } : XMFLOAT2{ CLVR_TILE_SIZE * 0.75f, along });
		}

		std::shared_ptr<TileDatabase> tileDb = Engine.GetResourceManager()->Load<TileDatabase>(Engine.GetResourceManager()->GetPath(ResourceManager::Directory::Assets, "tiles/tiles.json").c_str());

		doorComp.closedTile = roomData.closedDoorTile;
		doorComp.openTile = roomData.openDoorTile;
		doorComp.lockedTile = roomData.lockedDoorTile;

		TileID doorTileId = closed ? doorComp.closedTile : doorComp.openTile;

		const TileDef* doorTileDef = tileDb->Get(doorTileId);

		const SpriteRef ref = tileDb->GetSprite(*doorTileDef);
		if (!ref.valid)
			return;

		XMFLOAT4 sub;
		if (!tileDb->GetSubRect(*doorTileDef, sub))
			return;
			
		Entity doorSpriteEntity = ecs->CreateEntity();

		auto& spriteComp = ecs->CreateComponent<SpriteComponent>(doorSpriteEntity);
		Sprite& s = spriteComp.sprite;
		s.position = { 0.0f, 0.0f };
		s.size = { CLVR_TILE_SIZE, CLVR_TILE_SIZE };
		s.color = { 1.0f, 1.0f, 1.0f, 1.0f };
		s.SetTextureParams(ResourceManager::Directory::Assets, tileDb->TilesetPath(*doorTileDef));
		s.subRect = sub;
		s.uvRect = { ref.uv0.x, ref.uv0.y, ref.uv1.x - ref.uv0.x, ref.uv1.y - ref.uv0.y };
		s.pivot = { 0.5f, 0.5f };
		s.rotation = 0.0f;
		s.isOccluder = false;

		auto& spriteTransform = ecs->CreateComponent<Transform>(doorSpriteEntity);
		spriteTransform.SetParent(doorEntity, doorSpriteEntity);

		auto& renderer = Engine.GetECS()->GetSystem<Renderer>();
		s.layer = renderer.FindOrCreateSpriteLayer(CLVR_BASE_LAYER - 1);

		switch (door)
		{
			case DoorType::North:
				doorTransform.name = "Door_North";
				doorTransform.position = { 0.0f, (-RoomUtils::PitchY() - CLVR_TILE_SIZE * 0.5f) * 0.5f };

				spriteTransform.name = "DoorSprite";
				spriteTransform.position = { 0.0f, CLVR_TILE_SIZE * 0.75f };
				spriteTransform.rotation = XMConvertToRadians(180.0f);
				doorComp.type = DoorType::North;
				break;
			case DoorType::East:
				doorTransform.name = "Door_East";
				doorTransform.position = { (RoomUtils::PitchX() + CLVR_TILE_SIZE * 0.5f) * 0.5f, 0.0f };

				spriteTransform.name = "DoorSprite";
				spriteTransform.position = { -CLVR_TILE_SIZE * 0.75f, 0.0f };
				spriteTransform.rotation = XMConvertToRadians(-90.0f);
				doorComp.type = DoorType::East;
				break;
			case DoorType::South:
				doorTransform.name = "Door_South";
				doorTransform.position = { 0.0f, (RoomUtils::PitchY() + CLVR_TILE_SIZE * 0.5f) * 0.5f };

				spriteTransform.name = "DoorSprite";
				spriteTransform.position = { 0.0f, -CLVR_TILE_SIZE * 0.75f };
				spriteTransform.rotation = XMConvertToRadians(0.0f);
				doorComp.type = DoorType::South;
				break;
			case DoorType::West:
				doorTransform.name = "Door_West";
				doorTransform.position = { (-RoomUtils::PitchX() - CLVR_TILE_SIZE * 0.5f) * 0.5f, 0.0f };

				spriteTransform.name = "DoorSprite";
				spriteTransform.position = { CLVR_TILE_SIZE * 0.75f, 0.0f };
				spriteTransform.rotation = XMConvertToRadians(90.0f);
				doorComp.type = DoorType::West;
				break;
			default:
				break;
		}
	}

	Entity RoomLoader::SpawnDoorBlocker(Entity door, XMFLOAT2 halfExtents)
	{
		auto& ecs = Engine.GetECSRef();
		Entity blocker = ecs.CreateEntity();

		auto& t = ecs.CreateComponent<Transform>(blocker);
		t.SetParent(door, blocker);
		t.position = { 0.0f, 0.0f };   // centred on the door, follows its transform
		t.name = "DoorBlocker";

		CreateBoxCollider(Engine.GetECS()->GetSystem<World>(), blocker,
						  halfExtents.x, halfExtents.y, CollisionFilters::CC::Wall);
		return blocker;
	}

	bool RoomLoader::SpawnTile(const TileDef& tileDef, std::shared_ptr<TileDatabase> tileDb, Entity roomTransform,
							   XMFLOAT2 localPos, float rotation, float tileSize, unsigned int spriteLayerId)
	{
		// Resolve the sprite first, so a bad tile doesn't leave an orphan entity behind
		const SpriteRef ref = tileDb->GetSprite(tileDef);
		if (!ref.valid)
			return false;

		XMFLOAT4 sub;
		if (!tileDb->GetSubRect(tileDef, sub))
			return false;

		auto& ecs = Engine.GetECSRef();
		Entity tileEntity = ecs.CreateEntity();

		auto& transform = ecs.CreateComponent<Transform>(tileEntity);
		transform.SetParent(roomTransform, tileEntity);
		transform.position = localPos;
		transform.rotation = XMConvertToRadians(rotation);
		transform.name = "Tile_" + tileDef.name;

		auto& spriteComp = ecs.CreateComponent<SpriteComponent>(tileEntity);
		Sprite& s = spriteComp.sprite;
		s.position = { 0.0f, 0.0f };
		s.size = { tileSize, tileSize };
		s.color = { 1.0f, 1.0f, 1.0f, 1.0f };
		s.SetTextureParams(ResourceManager::Directory::Assets, tileDb->TilesetPath(tileDef));
		s.subRect = sub;
		s.uvRect = { ref.uv0.x, ref.uv0.y, ref.uv1.x - ref.uv0.x, ref.uv1.y - ref.uv0.y };
		s.pivot = { 0.5f, 0.5f };
		s.rotation = 0.0f;
		s.isOccluder = tileDef.occludesLight;

		// Assign the render layer here (see below)
		auto& renderer = Engine.GetECS()->GetSystem<Renderer>();
		s.layer = renderer.FindOrCreateSpriteLayer(spriteLayerId);

		if (tileDef.blocksMovement || tileDef.blocksProjectiles || tileDef.contactDamage > 0)
		{
			auto& rb = ecs.CreateComponent<RigidBody>(tileEntity);
			rb.bodyType = b2_staticBody;

			auto& collider = ecs.CreateComponent<BoxCollider>(tileEntity);
			collider.halfExtents = { tileSize * 0.5f, tileSize * 0.5f };
			collider.category = CollisionFilters::CollisionCategory::Obstacle;
		}

		return true;
	}

	bool RoomLoader::PlaceSpawner(Entity roomTransform, XMFLOAT2 localPos, int spawnerId)
	{
		if (spawnerId < 0)
			return false;
		auto& ecs = Engine.GetECSRef();
		Entity spawnerEntity = ecs.CreateEntity();
		auto& transform = ecs.CreateComponent<Transform>(spawnerEntity);
		transform.SetParent(roomTransform, spawnerEntity);
		transform.position = localPos;
		transform.name = "Spawner_" + std::to_string(spawnerId);
		auto& spawnerComp = ecs.CreateComponent<SpawnerComponent>(spawnerEntity);
		spawnerComp.dataId = spawnerId;
		return true;
	}

	Entity RoomLoader::SpawnRoom(const std::filesystem::path& path, const DungeonCell cell, const CellCoord cellCoord, std::shared_ptr<TileDatabase> tileDb, std::shared_ptr<BackdropDatabase> backdropDb,
							   XMFLOAT2 worldPos, float tileSize, unsigned int baseLayerId)
	{
		RoomData room;
		std::string error;
		if (!LoadRoomFromFile(path, *tileDb, room, error))
		{
			std::cerr << "Failed to load room: " << error << '\n';
			return entt::null;
		}
		return SpawnRoom(room, cell, cellCoord, tileDb, backdropDb, worldPos, tileSize, baseLayerId);
	}

	Entity RoomLoader::SpawnRoom(const RoomData& room, const DungeonCell cell, const CellCoord cellCoord, std::shared_ptr<TileDatabase> tileDb, std::shared_ptr<BackdropDatabase> backdropDb,
								   XMFLOAT2 worldPos, float tileSize, unsigned int baseLayerId)
	{
		Entity result = entt::null;
		auto& ecs = Engine.GetECSRef();
		Entity root = ecs.CreateEntity();
		auto& rootTransform = ecs.CreateComponent<Transform>(root);
		rootTransform.position = worldPos;
		rootTransform.name = "RoomRoot_" + std::to_string(cellCoord.x) + "_" + std::to_string(cellCoord.y);
		ecs.CreateComponent<RoomTag>(root);

		SpawnBackdrop(room, backdropDb, root, tileSize, baseLayerId);

		// Center the room on the root so the dungeon can place it by cell position
		const float halfW = (room.width - 2) * 0.5f;
		const float halfH = (room.height - 2) * 0.5f;

		for (size_t layerIdx = 0; layerIdx < room.visualLayers.size(); ++layerIdx)
		{
			const auto& layer = room.visualLayers[layerIdx];

			for (int y = 0; y < room.height; ++y)
			{
				for (int x = 0; x < room.width; ++x)
				{
					const TileID id = layer.At(x, y);
					if (id == 0)
						continue; // 0 = empty

					const TileDef* def = tileDb->Get(id);   // adapt to your TileDatabase lookup
					if (!def)
						continue;

					if (def->kind == TileKind::Spawner)
					{
						// TODO: Handle spawner tiles differently
						// For now, just skip them in the visual layer
						continue;
					}

					// Row 0 is the top of the file, so flip y if your world is y-up
					const XMFLOAT2 localPos{ (x - halfW - 0.5f) * tileSize, (halfH - y + 0.5f) * tileSize };
					const float rotation = 0.0f; // or get from tileDef if it has a rotation property

					if (!SpawnTile(*def, tileDb, root, localPos, rotation, tileSize,
								   baseLayerId - 1 - static_cast<unsigned int>(layerIdx)))
					{
						return result;
					}
				}
			}
		}

		// spawn layer

		SpawnerSystem& spawnerSystem = Engine.GetECS()->GetSystem<SpawnerSystem>();
		for (int y = 0; y < room.height; ++y)
		{
			for (int x = 0; x < room.width; ++x)
			{
				const TileID id = room.spawnLayer.At(x, y);
				if (id == 0)
					continue;
				const TileDef* def = tileDb->Get(id);
				if (!def || def->kind != TileKind::Spawner)
					continue;
				const XMFLOAT2 localPos{ (x - halfW - 0.5f) * tileSize, (halfH - y + 0.5f) * tileSize };
				int spawnerId = spawnerSystem.GetSpawnerDb()->FindId(def->spawnerName);
				if (PlaceSpawner(root, localPos, spawnerId))
				{
					// Spawning successful
				}
				else return result; // Spawning failed
			}
		}

		// create room colliders
		const float left   = (-halfW - 1.5f) * tileSize;
		const float right = (room.width - 1 - halfW + 0.5f) * tileSize;
		const float top = (halfH + 1.5f) * tileSize;
		const float bottom = (halfH - (room.height - 1) - 0.5f) * tileSize;

		const BackdropDef* bd = backdropDb ? backdropDb->Get(room.backdropId) : nullptr;
		const float thickness = (bd ? bd->wallThickness : 1) * tileSize;

		SpawnWalls(root, left, right, top, bottom, thickness, cell.connections, 2.0f * tileSize);

		auto& dungeonRuntime = Engine.GetECS()->GetSystem<DungeonRuntime>();
		bool isCleared = dungeonRuntime.IsRoomCleared(cellCoord);

		// check bit flags in room.doors to determine which doors exist and spawn triggers accordingly
		for (DoorType d : { DoorType::North, DoorType::East, DoorType::South, DoorType::West })
		{
			if (!(cell.connections & static_cast<std::uint8_t>(d)))
				continue;

			const RoomData& nextRoom = dungeonRuntime.GetNextRoomData(cellCoord, d);
			const RuntimeState& roomState = dungeonRuntime.GetRuntimeState(cellCoord);
			// if current room is normal, spawn next room's door; if current room is special, spawn current room's door
			if (cell.type == RoomType::Normal)
			{
				SpawnDoor(root, { tileSize * 0.5f, tileSize * 0.5f }, d, nextRoom, roomState);
			}
			else
			{
				SpawnDoor(root, { tileSize * 0.5f, tileSize * 0.5f }, d, room, roomState);
			}
		}

		result = root;
		return result;
	}

	Entity RoomLoader::SpawnWall(Entity root, XMFLOAT2 center, XMFLOAT2 halfExtents)
	{
		auto& ecs = Engine.GetECSRef();
		Entity wall = ecs.CreateEntity();

		auto& t = ecs.CreateComponent<Transform>(wall);
		t.SetParent(root, wall);
		t.position = center;   // local to the room root
		t.name = "Wall";

		CreateBoxCollider(Engine.GetECS()->GetSystem<World>(), wall,
						  halfExtents.x, halfExtents.y, CollisionFilters::CC::Wall);
		return wall;
	}

	void RoomLoader::SpawnWalls(Entity root, float left, float right, float top, float bottom,
								float thickness, DoorFlags doors, float doorWidth)
	{
		const float ht = thickness * 0.5f;
		const auto has = [&](DoorType d) { return (doors & static_cast<std::uint8_t>(d)) != 0; };

		// North and south span the full width including the corners
		SpawnWallSide(root, true, top + ht, left - thickness, right + thickness, ht, has(-DoorType::North), doorWidth);
		SpawnWallSide(root, true, bottom - ht, left - thickness, right + thickness, ht, has(-DoorType::South), doorWidth);
		// East and west only span the height between them
		SpawnWallSide(root, false, right + ht, bottom, top, ht, has(DoorType::East), doorWidth);
		SpawnWallSide(root, false, left - ht, bottom, top, ht, has(DoorType::West), doorWidth);
	}

	void RoomLoader::SpawnWallSide(Entity root, bool horizontal, float fixed, float from, float to,
								   float halfThickness, bool hasDoor, float doorWidth)
	{
		auto addSegment = [&](float a, float b)
		{
			if (b - a <= 0.001f)
				return; // gap as wide as the wall, nothing to spawn

			const float mid = (a + b) * 0.5f;
			const float half = (b - a + 0.85f * CLVR_TILE_SIZE) * 0.5f;
			if (horizontal)
				SpawnWall(root, { mid, fixed }, { half, halfThickness });
			else
				SpawnWall(root, { fixed, mid }, { halfThickness, half });
		};

		if (!hasDoor)
		{
			addSegment(from, to);
			return;
		}

		const float mid = (from + to) * 0.5f;
		addSegment(from, mid - doorWidth * 0.5f);
		addSegment(mid + doorWidth * 0.5f, to);
	}

	bool RoomLoader::SpawnBackdrop(const RoomData& room, std::shared_ptr<BackdropDatabase> backdropDb,
								   Entity roomRoot, float tileSize, unsigned int layerId)
	{
		const BackdropDef* def = backdropDb ? backdropDb->Get(room.backdropId) : nullptr;
		if (!def)
			return false; // no backdrop set, or unknown id

		const SpriteRef ref = backdropDb->Sprites().Get(room.backdropId);
		if (!ref.valid)
			return false;

		auto& ecs = Engine.GetECSRef();
		Entity e = ecs.CreateEntity();

		auto& transform = ecs.CreateComponent<Transform>(e);
		transform.SetParent(roomRoot, e);
		transform.position = { 0.0f, 0.0f };   // image is centered on the room (symmetric wall frame)

		auto& spriteComp = ecs.CreateComponent<SpriteComponent>(e);
		Sprite& s = spriteComp.sprite;
		s.position = { 0.0f, 0.0f };
		s.size = { def->widthTiles * tileSize, def->heightTiles * tileSize };   // whole image, frame included
		s.color = { 1.0f, 1.0f, 1.0f, 1.0f };
		s.uvRect = { ref.uv0.x, ref.uv0.y, ref.uv1.x - ref.uv0.x, ref.uv1.y - ref.uv0.y };
		s.pivot = { 0.5f, 0.5f };
		s.rotation = 0.0f;
		s.isOccluder = false;
		s.SetTextureParams(ResourceManager::Directory::Assets, def->image);

		auto& renderer = Engine.GetECS()->GetSystem<Renderer>();
		s.layer = renderer.FindOrCreateSpriteLayer(layerId);
		return true;
	}
}