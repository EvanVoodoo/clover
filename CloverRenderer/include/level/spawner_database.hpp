#pragma once
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>
#include "spawner_common.hpp"
#include <nlohmann/json.hpp>
#include "common.hpp"

namespace clvr
{
	using json = nlohmann::json;

	class SpawnerDatabase
	{
	public:
		SpawnerDatabase() = default;
		~SpawnerDatabase() = default;

		json ToJson() const;
		bool SaveToFile(const std::filesystem::path& path, std::string& error) const;
		bool LoadFromFile(const std::filesystem::path& path, std::string& error);

		std::string FindNextName(SpawnerData& data);

		// editing, for your ImGui window
		int Add(SpawnerData data);               // returns new id, or -1 if the name is taken
		bool Remove(int id);
		bool Rename(int id, const std::string& newName);
		SpawnerData* GetMutable(int id);
		const SpawnerData* Get(int id) const;
		int FindId(const std::string& name) const;     // -1 if unknown
		const std::vector<SpawnerData>& All() const { return m_spawners; }

	private:
		std::vector<SpawnerData> m_spawners;
		std::unordered_map<std::string, int> m_nameToId;
	};
}