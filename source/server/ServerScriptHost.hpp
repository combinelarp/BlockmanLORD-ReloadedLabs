/********************************************************************
filename:  ServerScriptHost.hpp
purpose:   ScriptSetting + Lua host bindings for the BlockmanLORD server.

This is the focused, linkable portion of the original 2020 server script
layer. The original ScriptManager loaded

    <root>/Media/Scripts/ServerGame/Common/base/BaseMain.lua
    <scriptDir>/ScriptMain.lua

and HostApi exposed the Lua API. HostApi itself depends on Server,
RoomManager, ClientPeer, behaviac and MySQL, none of which are part of
this build, so the host below registers the same function names for the
features this server actually implements (money, prefs, logging).
*********************************************************************/
#ifndef BLORD_SERVER_SCRIPT_HOST_HPP
#define BLORD_SERVER_SCRIPT_HOST_HPP

#include <cstdint>
#include <map>
#include <string>

struct PlayerMoney
{
	long long diamonds = 0;   // original JSON field "diamonds"
	long long gDiamonds = 0;  // original JSON field "gDiamonds"
	long long golds = 0;      // original JSON field "golds"
	bool loaded = false;
	std::string error;
};

class ServerScriptHost
{
public:
	struct Config
	{
		// Path returned by ScriptSetting::loadGameScriptDir(), e.g.
		// "Media/Scripts/ServerGame/Common/Debug". May be relative to the
		// process working directory or absolute (the media root is prepended
		// by ServerApp when the relative path does not exist).
		std::string scriptDir;

		// Original Server::getDataServerUrl() == config.blockymodsRewardAddr.
		std::string dataServerUrl;

		// Original ManorRequest::loadGameMoney endpoint.
		std::string moneyEndpoint = "/charmingtown/api/v1/inner/user/money/{userId}";

		// Original Server::WEB_HTTP_SECRET, overridable for deployments.
		std::string webSecret = "pq0194mxoqfh48L362G6R09T737E273X";

		// Selected row from Media/Scripts/ScriptSetting.csv.
		std::string gameType;
		std::string gameName;    // Name column (plugin/game name)
		std::string groupDirectory;
		std::string mapName;     // leaf of MapName
		std::string mapPath;     // raw MapName column
		std::string mapDir;      // resolved on-disk map directory
		std::string serverIp;
		int serverPort = 19130;
		int engineVersion = 0;
		int enable = 0;
		std::string remark;

		// Shared script roots. The server passes the discovered Media root so
		// the host works even when the selected game has an empty group dir.
		std::string commonScriptDir;
		std::string baseGameScriptDir;

		long connectTimeoutMs = 5000;
		long requestTimeoutMs = 10000;
	};

	static ServerScriptHost& instance();

	bool initialize(const Config& config, std::string* error);
	void shutdown();

	bool scriptsLoaded() const { return m_scriptsLoaded; }
	const std::string& scriptDir() const { return m_config.scriptDir; }

	// Runs the same HTTP GET as ManorRequest::loadGameMoney(userId) and caches
	// the parsed balance. This call is synchronous: it is used from console
	// commands and from Lua calls, both of which need the result immediately.
	PlayerMoney loadMoney(std::uint64_t userId);

	PlayerMoney cachedMoney(std::uint64_t userId) const;
	bool runLuaFile(const std::string& path, std::string* error);

	// In-memory equivalents of HostApi's PlayerPrefs bindings.
	void setBoolPref(const std::string& key, bool value);
	bool getBoolPref(const std::string& key) const;
	void setIntPref(const std::string& key, long long value);
	long long getIntPref(const std::string& key) const;
	void setFloatPref(const std::string& key, double value);
	double getFloatPref(const std::string& key) const;
	void setStringPref(const std::string& key, const std::string& value);
	std::string getStringPref(const std::string& key) const;

private:
	ServerScriptHost() = default;
	~ServerScriptHost() = default;
	ServerScriptHost(const ServerScriptHost&) = delete;
	ServerScriptHost& operator=(const ServerScriptHost&) = delete;

	void registerBindings();
	bool loadScriptFile(const std::string& path, std::string* error);
	std::string buildMoneyUrl(std::uint64_t userId) const;

	Config m_config;
	bool m_scriptsLoaded = false;
	bool m_luaReady = false;
	std::map<std::uint64_t, PlayerMoney> m_money;
	std::map<std::string, std::string> m_stringPrefs;
	std::map<std::string, long long> m_intPrefs;
	std::map<std::string, double> m_floatPrefs;
	std::map<std::string, bool> m_boolPrefs;
};

#endif // BLORD_SERVER_SCRIPT_HOST_HPP
