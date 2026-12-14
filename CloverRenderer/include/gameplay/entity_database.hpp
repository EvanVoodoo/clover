#pragma once
#include <filesystem>
#include <string>
#include "enemy.hpp"
#include "collectible.hpp"
#include <unordered_map>
#include <vector>
#include <nlohmann/json.hpp>

namespace clvr
{
	using json = nlohmann::json;
	class EntityDatabase
	{
	public:
		EntityDatabase() = default;
		~EntityDatabase() = default;
		json ToJson() const;
		bool SaveToFile(const std::filesystem::path& path, std::string& error) const;
		bool LoadFromFile(const std::filesystem::path& path, std::string& error);

		int FindEnemyId(const std::string& name) const;
		int FindCollectibleId(const std::string& name) const;
		const EnemyDef* GetEnemy(int id) const;
		const EnemyDef* GetEnemy(const std::string& name) const;
		const CollectibleDef* GetCollectible(int id) const;
		const CollectibleDef* GetCollectible(const std::string& name) const;
		EnemyDef* GetMutableEnemy(int id);
		EnemyDef* GetMutableEnemy(const std::string& name);
		CollectibleDef* GetMutableCollectible(int id);
		CollectibleDef* GetMutableCollectible(const std::string& name);
		const std::vector<EnemyDef> AllEnemies() const { return m_enemyDefs; }
		const std::vector<CollectibleDef> AllCollectibles() const { return m_collectibleDefs; }

		std::string FindNextEnemyName(EnemyDef& def);
		std::string FindNextCollectibleName(CollectibleDef& def);
		int RegisterEnemy(EnemyDef def);
		int RegisterCollectible(CollectibleDef def);

		bool UnregisterEnemy(int id);
		bool UnregisterCollectible(int id);
	private:
		std::vector<EnemyDef> m_enemyDefs;
		std::vector<CollectibleDef> m_collectibleDefs;
		std::unordered_map<std::string, int> m_enemyIds, m_collectibleIds;
	};
}