#include "level/spawner_database.hpp"
#include <fstream>
#include "resources/json_io.hpp"

namespace clvr
{
	namespace
	{
		const char* KindToString(clvr::SpawnKind k)
		{
			switch (k)
			{
				case clvr::SpawnKind::Enemy:       return "enemy";
				case clvr::SpawnKind::Collectible: return "collectible";
			}
			return "enemy";
		}
	}

	json SpawnerDatabase::ToJson() const
	{
		json spawners = json::array();
		for (const auto& d : m_spawners)
		{
			json pool = json::array();
			for (const auto& e : d.pool)
				pool.push_back({ { "prefab", e.prefab },{ "weight", e.weight } });

			spawners.push_back({
				{ "name", d.name },
				{ "kind", KindToString(d.kind) },
				{ "pool", std::move(pool) }
							   });
		}
		return { { "spawners", std::move(spawners) } };
	}

	bool SpawnerDatabase::SaveToFile(const std::filesystem::path& path, std::string& error) const
	{
		bool success = WriteJsonFile(path, ToJson());
		if (!success) { error = "Failed to write to " + path.string(); }
		return success;
		//std::filesystem::path tmp = path;
		//tmp += ".tmp";

		//{
		//	std::ofstream out(tmp, std::ios::trunc);
		//	if (!out) { error = "Cannot write " + tmp.string(); return false; }
		//	out << ToJson().dump(2);
		//	if (!out) { error = "Write failed for " + tmp.string(); return false; }
		//}

		//std::error_code ec;
		//std::filesystem::rename(tmp, path, ec);   // replaces the target on Windows and POSIX
		//if (ec) { error = "Rename failed: " + ec.message(); return false; }
		//return true;
	}

	bool SpawnerDatabase::LoadFromFile(const std::filesystem::path& path, std::string& error)
	{
		std::ifstream in(path);
		if (!in) { error = "Cannot open " + path.string(); return false; }

		json root = json::parse(in, nullptr, false);   // false = don't throw on bad JSON
		if (root.is_discarded() || !root.contains("spawners") || !root["spawners"].is_array())
		{
			error = "Invalid spawner file: " + path.string();
			return false;
		}

		std::vector<SpawnerData> loaded;
		std::unordered_map<std::string, int> names;

		for (const auto& j : root["spawners"])
		{
			SpawnerData d;
			d.name = j.value("name", "");
			if (d.name.empty()) { error = "Spawner without a name"; return false; }
			if (names.count(d.name)) { error = "Duplicate spawner: " + d.name; return false; }

			const std::string kind = j.value("kind", "");
			if (kind == "enemy")            d.kind = SpawnKind::Enemy;
			else if (kind == "collectible") d.kind = SpawnKind::Collectible;
			else { error = "Unknown kind '" + kind + "' in " + d.name; return false; }

			for (const auto& e : j.value("pool", json::array()))
			{
				SpawnEntry entry;
				entry.prefab = e.value("prefab", "");
				entry.weight = e.value("weight", 1.0f);
				if (entry.prefab.empty() || entry.weight <= 0.0f)
				{
					error = "Bad pool entry in " + d.name;
					return false;
				}
				d.pool.push_back(std::move(entry));
			}

			names[d.name] = static_cast<int>(loaded.size());
			loaded.push_back(std::move(d));
		}

		m_spawners = std::move(loaded);      // only replace on full success
		m_nameToId = std::move(names);
		return true;
	}

	std::string SpawnerDatabase::FindNextName(SpawnerData& data)
	{
		// find the next available name like "NewSpawner", "NewSpawner_1", "NewSpawner_2", etc.
		int suffix = 1;
		while (FindId(data.name + "_" + std::to_string(suffix)) != -1)
		{
			suffix++;
		}
		data.name += "_" + std::to_string(suffix);
		return data.name;
	}

	int SpawnerDatabase::Add(SpawnerData data)
	{
		if (data.name.empty()) return -1;

		if (m_nameToId.count(data.name))
		{
			FindNextName(data);
		}
		const int id = static_cast<int>(m_spawners.size());
		m_nameToId[data.name] = id;
		m_spawners.push_back(std::move(data));
		return id;
	}

	bool SpawnerDatabase::Remove(int id)
	{
		if (!Get(id)) return false;
		m_spawners.erase(m_spawners.begin() + id);
		m_nameToId.clear();                                   // ids after `id` shifted down
		for (int i = 0; i < static_cast<int>(m_spawners.size()); ++i)
			m_nameToId[m_spawners[i].name] = i;
		return true;
	}

	bool SpawnerDatabase::Rename(int id, const std::string& newName)
	{
		SpawnerData* d = GetMutable(id);
		if (!d || newName.empty() || m_nameToId.count(newName)) return false;
		m_nameToId.erase(d->name);
		d->name = newName;
		m_nameToId[newName] = id;
		return true;
	}

	SpawnerData* SpawnerDatabase::GetMutable(int id)
	{
		if (id < 0 || id >= static_cast<int>(m_spawners.size())) return nullptr;
		return &m_spawners[id];
	}

	const SpawnerData* SpawnerDatabase::Get(int id) const
	{
		if (id < 0 || id >= static_cast<int>(m_spawners.size())) return nullptr;
		return &m_spawners[id];
	}

	int SpawnerDatabase::FindId(const std::string& name) const
	{
		auto it = m_nameToId.find(name);
		return it != m_nameToId.end() ? it->second : -1;
	}
}