/********************************************************************
filename:  blord_server.hpp
purpose:   BlockmanLORD game server bootstrap (Engine-10096 + 2020 logic).
*********************************************************************/
#ifndef BLORD_SERVER_HPP
#define BLORD_SERVER_HPP

#include "api/EngineRuntime.hpp"
#include "ServerScriptHost.hpp"
#include "networking/GameNetwork.hpp"

#include <memory>
#include <string>

// Everything the server uses from the selected ScriptSetting.csv row.
struct SelectedGame
{
	std::string gameType;
	std::string pluginName;
	std::string groupDirectory;
	std::string mapName;
	std::string mapPath;
	std::string mapDir;
	std::string serverIp = "127.0.0.1";
	std::string remark;
	int serverPort = 19130;
	int engineVersion = 0;
	int enable = 0;
	bool mapDirFound = false;
};

class ServerApp
{
public:
	ServerApp();
	~ServerApp();

	ServerApp(const ServerApp&) = delete;
	ServerApp& operator=(const ServerApp&) = delete;

	int run(int argc, char** argv);

private:
	blord::compat::EngineRuntime m_runtime;
	ServerScriptHost::Config m_scriptConfig;
	SelectedGame m_game;
	std::unique_ptr<blord::compat::GameNetwork> m_gameNetwork;
};

#endif // BLORD_SERVER_HPP
