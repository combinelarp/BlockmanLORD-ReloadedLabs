#include "ScriptSetting.h"

#include "Object/Root.h"
#include "Util/PathUtil.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

namespace BLOCKMAN
{
	std::string ScriptSetting::m_gameType = "";
	std::string ScriptSetting::m_pluginName = "";
	std::string ScriptSetting::m_groupDirectory = "";
	std::string ScriptSetting::m_mapName = "gameName-debug";
	std::string ScriptSetting::m_mapPath = "";
	std::string ScriptSetting::m_serverIp = "127.0.0.1";
	int ScriptSetting::m_serverPort = 19130;
	int ScriptSetting::m_engineVersion = 90900;
	int ScriptSetting::m_enable = 0;
	std::string ScriptSetting::m_remark = "";
	String ScriptSetting::m_scriptPath = "";

	namespace
	{
		std::string trim(const std::string& text)
		{
			const std::string::size_type first = text.find_first_not_of(" \t\r\n");
			if (first == std::string::npos)
				return std::string();
			const std::string::size_type last = text.find_last_not_of(" \t\r\n");
			return text.substr(first, last - first + 1);
		}

		std::string stripBom(std::string text)
		{
			if (text.size() >= 3 &&
				static_cast<unsigned char>(text[0]) == 0xEF &&
				static_cast<unsigned char>(text[1]) == 0xBB &&
				static_cast<unsigned char>(text[2]) == 0xBF)
			{
				text.erase(0, 3);
			}
			return text;
		}

		// Keep empty cells: the new ScriptSetting.csv has an empty
		// GroupDirectory on the template row and a trailing Remark column.
		std::vector<std::string> splitLine(const std::string& line, char delimiter)
		{
			std::vector<std::string> cells;
			std::string::size_type start = 0;
			for (;;)
			{
				const std::string::size_type pos = line.find(delimiter, start);
				if (pos == std::string::npos)
				{
					cells.push_back(line.substr(start));
					break;
				}
				cells.push_back(line.substr(start, pos - start));
				start = pos + 1;
			}
			return cells;
		}

		bool parseInt(const std::string& text, int& value)
		{
			if (text.empty())
				return false;
			char* end = nullptr;
			const long parsed = std::strtol(text.c_str(), &end, 10);
			if (end == text.c_str())
				return false;
			value = static_cast<int>(parsed);
			return true;
		}

		std::string normalizePath(std::string path)
		{
			std::replace(path.begin(), path.end(), '\\', '/');
			std::string result;
			result.reserve(path.size());
			bool lastSlash = false;
			for (char c : path)
			{
				if (c == '/')
				{
					if (lastSlash)
						continue;
					lastSlash = true;
				}
				else
				{
					lastSlash = false;
				}
				result.push_back(c);
			}
			while (result.size() > 1 && result[result.size() - 1] == '/')
				result.erase(result.size() - 1);
			return result;
		}

		std::string leafName(const std::string& path)
		{
			const std::string::size_type slash = path.find_last_of('/');
			return slash == std::string::npos ? path : path.substr(slash + 1);
		}

		std::string joinPath(const std::string& left, const std::string& right)
		{
			if (left.empty())
				return right;
			if (right.empty())
				return left;
			return (left[left.size() - 1] == '/' ? left : left + "/") + right;
		}

		struct ScriptTable
		{
			std::vector<std::string> header;
			std::vector<std::vector<std::string>> rows;

			bool load(const std::string& filePath)
			{
				std::ifstream file(filePath.c_str(), std::ios::binary);
				if (!file)
					return false;

				std::vector<std::string> lines;
				std::string raw;
				while (std::getline(file, raw))
				{
					std::string line = stripBom(raw);
					if (!line.empty() && line[line.size() - 1] == '\r')
						line.erase(line.size() - 1);
					if (!trim(line).empty())
						lines.push_back(line);
				}
				if (lines.empty())
					return false;

				// The file is TSV in practice even though it is called .csv.
				// Support comma-separated copies as well.
				const char delimiter = lines[0].find('\t') != std::string::npos ? '\t' : ',';
				for (const std::string& line : lines)
				{
					std::vector<std::string> cells = splitLine(line, delimiter);
					for (std::string& cell : cells)
						cell = trim(cell);
					rows.push_back(cells);
				}
				header = rows.front();
				return true;
			}

			std::string get(const std::vector<std::string>& row, const char* name) const
			{
				for (std::string::size_type i = 0; i < header.size(); ++i)
				{
					if (header[i] == name && i < row.size())
						return row[i];
				}
				return std::string();
			}
		};

		std::string defaultCsvPath()
		{
#if LORD_PLATFORM == LORD_PLATFORM_WINDOWS
			return ".//Media/Scripts/ScriptSetting.csv";
#elif LORD_PLATFORM == LORD_PLATFORM_LINUX
			return PathUtil::ConcatPath(Root::Instance()->getRootPath(), "ScriptSetting.csv").c_str();
#else
			return PathUtil::ConcatPath(Root::Instance()->getRootPath(), "Media", "Scripts", "ScriptSetting.csv").c_str();
#endif
		}

		std::string buildScriptPath(bool isClient, const std::string& group, const std::string& name)
		{
			std::string path = "Media/Scripts/";
			path += isClient ? "ClientGame" : "ServerGame";
			// GroupDirectory is empty on the template row; do not emit "//".
			if (!group.empty())
				path = joinPath(path, group);
			if (!name.empty())
				path = joinPath(path, name);
			return path;
		}

		bool selectFromTable(const ScriptTable& table, const std::string& gameType,
			bool isClient, bool checkLock)
		{
			int maxWeight = -1;
			bool found = false;

			for (std::size_t i = 1; i < table.rows.size(); ++i)
			{
				const std::vector<std::string>& row = table.rows[i];
				const std::string type = table.get(row, "GameType");
				const std::string enableText = table.get(row, "Enable");
				int weight = 0;
				const bool hasWeight = parseInt(enableText, weight);

				if (isClient)
				{
					// Client selection matches GameType and ignores Enable.
					if (!gameType.empty() && gameType != type)
						continue;
					if (!hasWeight)
						weight = 0; // skip the Chinese translation header
				}
				else
				{
					// Enable doubles as priority: 0 disables a row, larger
					// values win. Non-numeric rows are headers/comments.
					if (!hasWeight || weight <= 0)
						continue;
				}

				if (checkLock && !type.empty() && PathUtil::IsFileExist((type + ".lock").c_str()))
					continue;

				if (found && weight <= maxWeight)
					continue;

				const std::string group = table.get(row, "GroupDirectory");
				const std::string name = table.get(row, "Name");
				std::string mapRaw = normalizePath(table.get(row, "MapName"));
				while (mapRaw.size() > 1 && mapRaw[mapRaw.size() - 1] == '/')
					mapRaw.erase(mapRaw.size() - 1);

				ScriptSetting::m_gameType = type;
				ScriptSetting::m_pluginName = name;
				ScriptSetting::m_groupDirectory = group;
				ScriptSetting::m_mapPath = mapRaw;
				ScriptSetting::m_mapName = leafName(mapRaw);
				if (ScriptSetting::m_mapName.empty())
					ScriptSetting::m_mapName = type.empty() ? std::string("gameName-debug") : type;
				ScriptSetting::m_serverIp = table.get(row, "ServerIP");
				if (ScriptSetting::m_serverIp.empty())
					ScriptSetting::m_serverIp = "127.0.0.1";
				int port = 0;
				ScriptSetting::m_serverPort = parseInt(table.get(row, "ServerPort"), port) ? port : 19130;
				int version = 0;
				ScriptSetting::m_engineVersion = parseInt(table.get(row, "EngineVersion"), version) ? version : 90900;
				ScriptSetting::m_enable = weight;
				ScriptSetting::m_remark = table.get(row, "Remark");
				ScriptSetting::m_scriptPath = buildScriptPath(isClient, group, name).c_str();

				maxWeight = weight;
				found = true;
			}

			if (found && ScriptSetting::m_mapName.empty())
				ScriptSetting::m_mapName = "gameName-debug";
			return found;
		}
	}

	String ScriptSetting::loadGameScriptDirFromFile(const String& csvPath, const String& gameType,
		bool isClient, bool checkLock)
	{
		ScriptTable table;
		if (!table.load(csvPath.c_str()))
		{
			LordLogError("Can not open ScriptSetting setting file %s", csvPath.c_str());
			return "";
		}
		if (!selectFromTable(table, gameType.c_str(), isClient, checkLock))
			return "";
		return m_scriptPath;
	}

	String ScriptSetting::loadGameScriptDir(const String& gameType, bool isClient, bool checkLock)
	{
		return loadGameScriptDirFromFile(String(defaultCsvPath().c_str()), gameType, isClient, checkLock);
	}

	void ScriptSetting::loadAllGameResource()
	{
		ScriptTable table;
		if (!table.load(defaultCsvPath()))
		{
			LordLogError("Can not open ScriptSetting setting file %s", defaultCsvPath().c_str());
			return;
		}

		for (std::size_t i = 1; i < table.rows.size(); ++i)
		{
			const std::vector<std::string>& row = table.rows[i];
			int weight = 0;
			if (!parseInt(table.get(row, "Enable"), weight) || weight <= 0)
				continue;

			const std::string scriptPath = buildScriptPath(true,
				table.get(row, "GroupDirectory"), table.get(row, "Name"));
			const String cfgPath = PathUtil::ConcatPath(Root::Instance()->getRootPath(),
				scriptPath.c_str(), "res", "resource.cfg");
			if (PathUtil::IsFileExist(cfgPath))
				Root::Instance()->loadResourceByConfig(scriptPath.c_str(), cfgPath);
		}
	}
}
