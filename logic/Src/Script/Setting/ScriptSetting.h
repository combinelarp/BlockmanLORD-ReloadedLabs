#pragma once

#ifndef __SCRIPT_SETTING_HEADER__
#define __SCRIPT_SETTING_HEADER__

#include <map>
#include "Core.h"

using namespace LORD;

namespace BLOCKMAN
{
	class ScriptSetting
	{
	public:
		static std::string m_gameType;       // GameType column (e.g. g1000)
		static std::string m_pluginName;     // Name column (e.g. Sample)
		static std::string m_groupDirectory; // GroupDirectory column (may be empty)
		static std::string m_mapName;        // leaf directory of MapName (e.g. m1000)
		static std::string m_mapPath;        // raw MapName column (e.g. maps/g1000/m1000)
		static std::string m_serverIp;
		static int m_serverPort;
		static int m_engineVersion;
		static int m_enable;                 // Enable column, used as priority
		static std::string m_remark;
		static String m_scriptPath;

		static String loadGameScriptDir(const String& gameType, bool isClient, bool checkLock = true);

		// Explicit-file variant used by the headless server: the legacy Windows
		// implementation hard-coded ".//Media/Scripts/ScriptSetting.csv" and
		// broke when the process was launched from another directory.
		static String loadGameScriptDirFromFile(const String& csvPath, const String& gameType,
			bool isClient, bool checkLock = true);

		static String getScriptPath() {
			return m_scriptPath;
		};
		static void loadAllGameResource();
	};
}

#endif // !__SCRIPT_SETTING_HEADER__
