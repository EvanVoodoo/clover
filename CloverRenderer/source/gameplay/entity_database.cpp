#include "gameplay/entity_database.hpp"
#include <fstream>
#include "resources/json_io.hpp"

namespace clvr
{
    json EntityDatabase::ToJson() const
    {
		json enemies = json::array();
		for (const auto& e : m_enemyDefs)
			enemies.push_back(e);
		json collectibles = json::array();
		for (const auto& c : m_collectibleDefs)
			collectibles.push_back(c);
		return { { "enemies", std::move(enemies) },{ "collectibles", std::move(collectibles) } };
    }
    bool EntityDatabase::SaveToFile(const std::filesystem::path& path, std::string& error) const
    {
		bool success = WriteJsonFile(path, ToJson());
		if (!success) { error = "Failed to write to " + path.string(); }
		return success;

        //std::filesystem::path tmp = path;
        //tmp += ".tmp";

        //{
        //    std::ofstream out(tmp, std::ios::trunc);
        //    if (!out) { error = "Cannot write " + tmp.string(); return false; }
        //    out << ToJson().dump(2);
        //    if (!out) { error = "Write failed for " + tmp.string(); return false; }
        //}

        //std::error_code ec;
        //std::filesystem::rename(tmp, path, ec);   // replaces the target on Windows and POSIX
        //if (ec) { error = "Rename failed: " + ec.message(); return false; }
        //return true;
    }
    bool EntityDatabase::LoadFromFile(const std::filesystem::path& path, std::string& error)
    {
        std::ifstream in(path);
        if (!in) { error = "Cannot read " + path.string(); return false; }

        json data;
        in >> data;
        if (!in) { error = "Failed to parse JSON from " + path.string(); return false; }

        // Load enemies
        if (data.contains("enemies")) {
            for (const auto& e : data["enemies"]) {
                EnemyDef def;
                from_json(e, def);
                RegisterEnemy(def);
            }
        }

        // Load collectibles
        if (data.contains("collectibles")) {
            for (const auto& c : data["collectibles"]) {
                CollectibleDef def;
                from_json(c, def);
                RegisterCollectible(def);
            }
        }

        return true;
    }
    int EntityDatabase::FindEnemyId(const std::string& name) const
    {
		auto it = m_enemyIds.find(name);
		if (it != m_enemyIds.end()) {
			return it->second;
		}
		return -1;
    }
    int EntityDatabase::FindCollectibleId(const std::string& name) const
    {
		auto it = m_collectibleIds.find(name);
		if (it != m_collectibleIds.end()) {
			return it->second;
		}
		return -1;
    }
    const EnemyDef* EntityDatabase::GetEnemy(int id) const
    {
		bool validId = (id >= 0 && id < static_cast<int>(m_enemyDefs.size()));
		if (validId) {
			return &m_enemyDefs[id];
		}
		return nullptr;
    }
    const EnemyDef* EntityDatabase::GetEnemy(const std::string& name) const
    {
        int id = FindEnemyId(name);
        if (id != -1) {
            return GetEnemy(id);
        }
		return nullptr;
    }
    const CollectibleDef* EntityDatabase::GetCollectible(int id) const
    {
        bool validId = (id >= 0 && id < static_cast<int>(m_collectibleDefs.size()));
        if (validId) {
            return &m_collectibleDefs[id];
        }
        return nullptr;
    }
    const CollectibleDef* EntityDatabase::GetCollectible(const std::string& name) const
    {
		int id = FindCollectibleId(name);
		if (id != -1) {
			return GetCollectible(id);
		}
		return nullptr;
    }
    EnemyDef* EntityDatabase::GetMutableEnemy(int id)
    {
        bool validId = (id >= 0 && id < static_cast<int>(m_enemyDefs.size()));
        if (validId) {
            return &m_enemyDefs[id];
        }
        return nullptr;
    }
    EnemyDef* EntityDatabase::GetMutableEnemy(const std::string& name)
    {
        int id = FindEnemyId(name);
        if (id != -1) {
            return GetMutableEnemy(id);
        }
        return nullptr;
    }
    CollectibleDef* EntityDatabase::GetMutableCollectible(int id)
    {
        bool validId = (id >= 0 && id < static_cast<int>(m_collectibleDefs.size()));
        if (validId) {
            return &m_collectibleDefs[id];
        }
        return nullptr;
    }
    CollectibleDef* EntityDatabase::GetMutableCollectible(const std::string& name)
    {
        int id = FindCollectibleId(name);
        if (id != -1) {
            return GetMutableCollectible(id);
        }
        return nullptr;
    }
	std::string EntityDatabase::FindNextEnemyName(EnemyDef& def)
	{
		int suffix = 1;
		while (FindEnemyId(def.name + "_" + std::to_string(suffix)) != -1)
		{
			suffix++;
		}
		def.name += "_" + std::to_string(suffix);
		return def.name;
	}
    std::string EntityDatabase::FindNextCollectibleName(CollectibleDef& def)
    {
        int suffix = 1;
        while (FindCollectibleId(def.name + "_" + std::to_string(suffix)) != -1)
        {
            suffix++;
        }
        def.name += "_" + std::to_string(suffix);
        return def.name;
    }
    int EntityDatabase::RegisterEnemy(EnemyDef def)
    {
		if (def.name.empty()) return -1;
		int id = FindEnemyId(def.name);
		if (id != -1) {
			FindNextEnemyName(def);
		}
		const int finalId = static_cast<int>(m_enemyDefs.size());
		m_enemyDefs.push_back(def);
		m_enemyIds[def.name] = finalId;
        return finalId;
    }
    int EntityDatabase::RegisterCollectible(CollectibleDef def)
    {
		if (def.name.empty()) return -1;
		int id = FindCollectibleId(def.name);
		if (id != -1) {
			FindNextCollectibleName(def);
		}
		const int finalId = static_cast<int>(m_collectibleDefs.size());
		m_collectibleDefs.push_back(def);
		m_collectibleIds[def.name] = finalId;
		return finalId;
    }
    bool EntityDatabase::UnregisterEnemy(int id)
    {
        bool validId = (id >= 0 && id < static_cast<int>(m_enemyDefs.size()));
        if (validId) {
            m_enemyDefs.erase(m_enemyDefs.begin() + id);
            m_enemyIds.clear();
            for (size_t i = 0; i < m_enemyDefs.size(); ++i) {
                m_enemyIds[m_enemyDefs[i].name] = static_cast<int>(i);
            }
            return true;
        }
        return false;
    }
    bool EntityDatabase::UnregisterCollectible(int id)
    {
        bool validId = (id >= 0 && id < static_cast<int>(m_collectibleDefs.size()));
        if (validId) {
            m_collectibleDefs.erase(m_collectibleDefs.begin() + id);
            m_collectibleIds.clear();
            for (size_t i = 0; i < m_collectibleDefs.size(); ++i) {
                m_collectibleIds[m_collectibleDefs[i].name] = static_cast<int>(i);
            }
            return true;
        }
        return false;
    }
}