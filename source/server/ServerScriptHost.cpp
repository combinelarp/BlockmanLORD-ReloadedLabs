#include "ServerScriptHost.hpp"

#include "LuaRegister/Template/LuaEngine.h"

// Pull in the auto-registration units for the 2020 logic classes. Each
// _BEGIN_REGISTER_CLASS macro creates a static AutoRunner that installs the
// class table as a Lua global (LogicSetting, ItemStack, Entity, World, ...).
// Without this include the scripts loaded below see none of those globals and
// fail with "attempt to index global 'LogicSetting' (a nil value)".
#include "LuaRegister/Content/AutoLogicRegister.h"

#include "Util/sha1.h"

#include "curl/curl.h"
#include "rapidjson/document.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iostream>
#include <sstream>

namespace
{
	const char* kUserAgent = "BlockmanLORD-GameServer/1.0";

	std::size_t writeBody(char* data, std::size_t size, std::size_t count, void* user)
	{
		const std::size_t bytes = size * count;
		static_cast<std::string*>(user)->append(data, bytes);
		return bytes;
	}

	std::string pathJoin(const std::string& left, const std::string& right)
	{
		if (left.empty())
			return right;
		if (right.empty())
			return left;
		const char last = left[left.size() - 1];
		if (last == '/' || last == '\\')
			return left + right;
		return left + "/" + right;
	}

	std::string fileStem(const std::string& path)
	{
		const std::string::size_type slash = path.find_last_of("/\\");
		return slash == std::string::npos ? path : path.substr(slash + 1);
	}

	ServerScriptHost& host()
	{
		return ServerScriptHost::instance();
	}

	void pushMoney(lua_State* L, const PlayerMoney& money)
	{
		lua_newtable(L);
		lua_pushinteger(L, static_cast<lua_Integer>(money.diamonds));
		lua_setfield(L, -2, "diamonds");
		lua_pushinteger(L, static_cast<lua_Integer>(money.gDiamonds));
		lua_setfield(L, -2, "gDiamonds");
		lua_pushinteger(L, static_cast<lua_Integer>(money.golds));
		lua_setfield(L, -2, "golds");
		lua_pushboolean(L, money.loaded ? 1 : 0);
		lua_setfield(L, -2, "loaded");
		lua_pushstring(L, money.error.c_str());
		lua_setfield(L, -2, "error");
	}

	std::uint64_t checkUserId(lua_State* L, int index)
	{
		if (lua_isstring(L, index) && !lua_isnumber(L, index))
		{
			const char* text = lua_tostring(L, index);
			return text ? std::strtoull(text, nullptr, 10) : 0;
		}
		return static_cast<std::uint64_t>(luaL_checknumber(L, index));
	}

	// HostApi.loadGameMoney(platformUserId)
	// Original: ManorRequest::loadGameMoney(userId), result delivered later via
	// packet. Here the call completes synchronously and also returns the
	// balance table so scripts can use it directly.
	int l_loadGameMoney(lua_State* L)
	{
		const std::uint64_t userId = checkUserId(L, 1);
		pushMoney(L, host().loadMoney(userId));
		return 1;
	}

	// HostApi.getPlayerMoney(platformUserId) -> { diamonds, gDiamonds, golds }
	int l_getPlayerMoney(lua_State* L)
	{
		const std::uint64_t userId = checkUserId(L, 1);
		pushMoney(L, host().cachedMoney(userId));
		return 1;
	}

	int l_putBoolPrefs(lua_State* L)
	{
		host().setBoolPref(luaL_checkstring(L, 1), lua_toboolean(L, 2) != 0);
		return 0;
	}

	int l_getBoolPrefs(lua_State* L)
	{
		lua_pushboolean(L, host().getBoolPref(luaL_checkstring(L, 1)));
		return 1;
	}

	int l_putIntPrefs(lua_State* L)
	{
		host().setIntPref(luaL_checkstring(L, 1),
			static_cast<long long>(luaL_checknumber(L, 2)));
		return 0;
	}

	int l_getIntPrefs(lua_State* L)
	{
		lua_pushinteger(L, static_cast<lua_Integer>(
			host().getIntPref(luaL_checkstring(L, 1))));
		return 1;
	}

	int l_putFloatPrefs(lua_State* L)
	{
		host().setFloatPref(luaL_checkstring(L, 1), luaL_checknumber(L, 2));
		return 0;
	}

	int l_getFloatPrefs(lua_State* L)
	{
		lua_pushnumber(L, host().getFloatPref(luaL_checkstring(L, 1)));
		return 1;
	}

	int l_putStringPrefs(lua_State* L)
	{
		host().setStringPref(luaL_checkstring(L, 1), luaL_checkstring(L, 2));
		return 0;
	}

	int l_getStringPrefs(lua_State* L)
	{
		lua_pushstring(L, host().getStringPref(luaL_checkstring(L, 1)).c_str());
		return 1;
	}

	int l_log(lua_State* L)
	{
		const char* message = luaL_checkstring(L, 1);
		const int level = static_cast<int>(luaL_optnumber(L, 2, 0));
		std::ostream& out = (level >= 2) ? std::cerr : std::cout;
		out << "[Lua] " << (message ? message : "") << "\n";
		return 0;
	}

	int l_curTimeString(lua_State* L)
	{
		char buffer[32] = { 0 };
		std::snprintf(buffer, sizeof(buffer), "%lld",
			static_cast<long long>(std::time(nullptr)));
		lua_pushstring(L, buffer);
		return 1;
	}

	int l_stopServer(lua_State* L)
	{
		(void)L;
		std::cout << "[Lua] HostApi.stopServer() requested; stop with the console "
			"command 'exit'.\n";
		return 0;
	}
}

ServerScriptHost& ServerScriptHost::instance()
{
	static ServerScriptHost host;
	return host;
}

bool ServerScriptHost::initialize(const Config& config, std::string* error)
{
	shutdown();
	m_config = config;

	if (m_config.dataServerUrl.empty())
	{
		if (const char* env = std::getenv("BLORD_DATA_SERVER_URL"))
			m_config.dataServerUrl = env;
	}
	if (const char* env = std::getenv("BLORD_MONEY_ENDPOINT"))
		m_config.moneyEndpoint = env;
	if (const char* env = std::getenv("BLORD_WEB_SECRET"))
		m_config.webSecret = env;

	if (m_config.scriptDir.empty())
	{
		if (error)
			*error = "ScriptSetting did not select an enabled server script directory";
		return false;
	}

	registerBindings();

	// ScriptManager::loadScript() registered the active script directory so the
	// game scripts can require each other. Mirror that for every root we use.
	{
		lua_State* L = LuaEngine::getInstance()->getLuaState();
		(void)L;
		if (!m_config.scriptDir.empty())
			LuaEngine::getInstance()->addScriptDir(m_config.scriptDir.c_str());
	}

	// Original Server::initialize() on Windows loaded BaseGame/Loader.lua, then
	// the shared Common scripts, before the selected game scripts.
	std::string commonDir = m_config.commonScriptDir;
	std::string baseGameDir = m_config.baseGameScriptDir;
	if (commonDir.empty() || baseGameDir.empty())
	{
		const std::string::size_type serverGame = m_config.scriptDir.find("ServerGame");
		if (serverGame != std::string::npos)
		{
			const std::string prefix = m_config.scriptDir.substr(0, serverGame);
			if (commonDir.empty())
				commonDir = pathJoin(prefix + "ServerGame", "Common");
			if (baseGameDir.empty())
				baseGameDir = prefix + "BaseGame";
		}
	}

	bool loadedAny = false;
	std::string firstError;
	if (!baseGameDir.empty())
	{
		const std::string loader = pathJoin(baseGameDir, "Loader.lua");
		std::ifstream probe(loader);
		if (probe)
		{
			std::string loadError;
			if (loadScriptFile(loader, &loadError))
			{
				loadedAny = true;
				std::cout << "Script: " << loader << "\n";
			}
			else if (firstError.empty())
				firstError = loadError;
		}
	}
	if (!commonDir.empty())
	{
		const std::string baseMain = pathJoin(pathJoin(commonDir, "base"), "BaseMain.lua");
		std::ifstream probe(baseMain);
		if (probe)
		{
			std::string loadError;
			if (loadScriptFile(baseMain, &loadError))
			{
				loadedAny = true;
				std::cout << "Script: " << baseMain << "\n";
			}
			else if (firstError.empty())
				firstError = loadError;
		}
	}

	const std::string mainPath = pathJoin(m_config.scriptDir, "ScriptMain.lua");
	std::ifstream mainProbe(mainPath);
	if (mainProbe)
	{
		std::string loadError;
		if (loadScriptFile(mainPath, &loadError))
		{
			loadedAny = true;
			std::cout << "Script: " << mainPath << "\n";
		}
		else if (firstError.empty())
			firstError = loadError;
	}

	if (!loadedAny)
	{
		if (error)
			*error = firstError.empty()
				? ("no server Lua found under " + m_config.scriptDir)
				: firstError;
		return false;
	}

	m_scriptsLoaded = true;
	return true;
}

void ServerScriptHost::shutdown()
{
	m_scriptsLoaded = false;
	m_luaReady = false;
	m_money.clear();
	m_stringPrefs.clear();
	m_intPrefs.clear();
	m_floatPrefs.clear();
	m_boolPrefs.clear();
}

void ServerScriptHost::registerBindings()
{
	lua_State* L = LuaEngine::getInstance()->getLuaState();
	if (!L)
		return;

	lua_newtable(L);
	auto add = [L](const char* name, lua_CFunction fn) {
		lua_pushcfunction(L, fn);
		lua_setfield(L, -2, name);
	};
	add("loadGameMoney", l_loadGameMoney);
	add("getPlayerMoney", l_getPlayerMoney);
	add("putBoolPrefs", l_putBoolPrefs);
	add("getBoolPrefs", l_getBoolPrefs);
	add("putIntPrefs", l_putIntPrefs);
	add("getIntPrefs", l_getIntPrefs);
	add("putFloatPrefs", l_putFloatPrefs);
	add("getFloatPrefs", l_getFloatPrefs);
	add("putStringPrefs", l_putStringPrefs);
	add("getStringPrefs", l_getStringPrefs);
	add("log", l_log);
	add("curTimeString", l_curTimeString);
	add("stopServer", l_stopServer);
	lua_setglobal(L, "HostApi");

	// BaseMain.lua normally creates this table. Define it here as well so a
	// game script can log even when the shared Common scripts are absent.
	lua_newtable(L);
	auto addStr = [L](const char* name, const std::string& value) {
		lua_pushstring(L, value.c_str());
		lua_setfield(L, -2, name);
	};
	auto addInt = [L](const char* name, int value) {
		lua_pushinteger(L, static_cast<lua_Integer>(value));
		lua_setfield(L, -2, name);
	};
	add("log", l_log);
	add("now", l_curTimeString);
	addStr("gameType", m_config.gameType);
	addStr("name", m_config.gameName);
	addStr("groupDirectory", m_config.groupDirectory);
	addStr("mapName", m_config.mapName);
	addStr("mapPath", m_config.mapPath);
	addStr("mapDir", m_config.mapDir);
	addStr("serverIp", m_config.serverIp);
	addInt("serverPort", m_config.serverPort);
	addInt("engineVersion", m_config.engineVersion);
	addInt("enable", m_config.enable);
	addStr("remark", m_config.remark);
	addStr("scriptDir", m_config.scriptDir);
	lua_setglobal(L, "GameServer");

	// The 2020 server registers ~300 script event globals (PlayerLoginEvent,
	// BlockBreakEvent, ...) from LuaRegister/Server/ScriptEvent_Register.cpp.
	// Those handlers all work on the world/entity layer, which this server does
	// not run, so none of them are registered here. The shared Common scripts
	// assume the globals exist (e.g. AnalyticsListener calls
	// GameAnalyticsInitEvent.registerCallBack), and indexing a missing global
	// aborts script loading. Provide inert IScriptEvent-shaped stubs on demand:
	// registration is accepted, invoke() is a no-op because no event source
	// exists in this build.
	static const char* kEventStubs = R"LUA(
        do
            local function makeEventStub(name)
                local event = { subscribers = {}, eventName = name }
                function event.append(other)
                    if type(other) == "table" and type(other.subscribers) == "table" then
                        for _, subscriber in pairs(other.subscribers) do
                            table.insert(event.subscribers, subscriber)
                        end
                    end
                end
                function event.registerCallBack(callback)
                    if callback then
                        table.insert(event.subscribers, callback)
                    end
                end
                function event.unregisterCallBack(callback)
                    for pos, subscriber in pairs(event.subscribers) do
                        if subscriber == callback then
                            table.remove(event.subscribers, pos)
                            break
                        end
                    end
                end
                function event.unregisterAll()
                    event.subscribers = {}
                end
                function event.hasSubscriber()
                    return #event.subscribers > 0
                end
                -- No game event reaches Lua here; invoking handlers would only
                -- ring them against state this server does not have.
                function event.invoke()
                    return true
                end
                return event
            end

            local mt = getmetatable(_G) or {}
            local previous = mt.__index
            mt.__index = function(t, key)
                if type(key) == "string" and key:sub(-5) == "Event" then
                    local stub = makeEventStub(key)
                    rawset(t, key, stub)
                    return stub
                end
                if type(previous) == "function" then
                    return previous(t, key)
                end
                if type(previous) == "table" then
                    return previous[key]
                end
                return nil
            end
            setmetatable(_G, mt)
        end
    )LUA";
	if (luaL_dostring(L, kEventStubs) != 0)
	{
		const char* message = lua_tostring(L, -1);
		std::cerr << "WARN: could not install script event stubs: "
			<< (message ? message : "unknown error") << "\n";
		lua_pop(L, 1);
	}

	m_luaReady = true;
	std::cout << "Lua host API registered (HostApi, GameServer config/log).\n";
}

bool ServerScriptHost::loadScriptFile(const std::string& path, std::string* error)
{
	lua_State* L = LuaEngine::getInstance()->getLuaState();
	if (!L)
	{
		if (error)
			*error = "Lua state is not available";
		return false;
	}

	// ScriptManager::loadScript() passed a *directory* to addScriptDir. Here we
	// are given the file, so extend package.path with the directory holding it
	// and that directory's parent. The original game layout puts
	// <Common>/base/BaseMain.lua next to <Common>/base/Base.lua and the script
	// itself does require("base.Base"), which only resolves when <Common> is on
	// package.path. Appending the file path (as before) produced entries such as
	// "<Common>/base/BaseMain.lua/?.lua" and made every require fail.
	{
		const std::string::size_type slash = path.find_last_of("/\\");
		if (slash != std::string::npos && slash > 0)
		{
			const std::string dir = path.substr(0, slash);
			LuaEngine::getInstance()->addScriptDir(dir.c_str());
			const std::string::size_type parentSlash = dir.find_last_of("/\\");
			if (parentSlash != std::string::npos && parentSlash > 0)
				LuaEngine::getInstance()->addScriptDir(dir.substr(0, parentSlash).c_str());
		}
	}

	const int top = lua_gettop(L);
	if (luaL_loadfile(L, path.c_str()) != 0)
	{
		const char* message = lua_tostring(L, -1);
		if (error)
			*error = std::string(fileStem(path)) + ": " + (message ? message : "load failed");
		lua_settop(L, top);
		return false;
	}
	if (lua_pcall(L, 0, 0, 0) != 0)
	{
		const char* message = lua_tostring(L, -1);
		if (error)
			*error = std::string(fileStem(path)) + ": " + (message ? message : "runtime error");
		lua_settop(L, top);
		return false;
	}
	lua_settop(L, top);
	return true;
}

bool ServerScriptHost::runLuaFile(const std::string& path, std::string* error)
{
	return loadScriptFile(path, error);
}

std::string ServerScriptHost::buildMoneyUrl(std::uint64_t userId) const
{
	std::string base = m_config.dataServerUrl;
	while (!base.empty() && (base[base.size() - 1] == '/' || base[base.size() - 1] == '\\'))
		base.erase(base.size() - 1);
	if (base.empty())
		return "";

	std::string endpoint = m_config.moneyEndpoint;
	const std::string placeholder = "{userId}";
	const std::string id = std::to_string(userId);
	const std::string::size_type pos = endpoint.find(placeholder);
	if (pos == std::string::npos)
		endpoint += "/" + id;
	else
		endpoint.replace(pos, placeholder.size(), id);

	std::string url = base + (endpoint.empty() || endpoint[0] == '/' ? "" : "/") + endpoint;

	// ManorRequest::asyncGet() signs timestamp+nonce with WEB_HTTP_SECRET and
	// appends timestamp, nonce and signature as query parameters.
	const unsigned int timestamp = static_cast<unsigned int>(std::time(nullptr));
	const std::string nonce = std::to_string(timestamp);
	SHA1 sha1;
	sha1.update(m_config.webSecret + std::to_string(timestamp) + nonce);
	const std::string signature = sha1.final();

	url += (url.find('?') == std::string::npos ? "?" : "&");
	url += "timestamp=" + std::to_string(timestamp);
	url += "&nonce=" + nonce;
	url += "&signature=" + signature;
	return url;
}

PlayerMoney ServerScriptHost::loadMoney(std::uint64_t userId)
{
	PlayerMoney money;

	const std::string url = buildMoneyUrl(userId);
	if (url.empty())
	{
		money.error = "data server url is empty (set blockymodsRewardAddr in "
			"serverConfig.json or BLORD_DATA_SERVER_URL)";
		std::cerr << "[money] " << money.error << "\n";
		m_money[userId] = money;
		return money;
	}

	static const bool curlReady = []() {
		curl_global_init(CURL_GLOBAL_DEFAULT);
		return true;
	}();
	(void)curlReady;

	CURL* curl = curl_easy_init();
	if (!curl)
	{
		money.error = "curl_easy_init failed";
		m_money[userId] = money;
		return money;
	}

	std::string body;
	char errorBuffer[CURL_ERROR_SIZE] = { 0 };
	curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
	curl_easy_setopt(curl, CURLOPT_USERAGENT, kUserAgent);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeBody);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
	curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errorBuffer);
	curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, m_config.connectTimeoutMs);
	curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, m_config.requestTimeoutMs);
	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);

	curl_slist* headers = curl_slist_append(nullptr, "Content-Type: application/json");
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

	std::cout << "[money] GET " << url << "\n";
	const CURLcode result = curl_easy_perform(curl);
	long status = 0;
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
	curl_slist_free_all(headers);
	curl_easy_cleanup(curl);

	if (result != CURLE_OK)
	{
		money.error = errorBuffer[0] ? errorBuffer : curl_easy_strerror(result);
		std::cerr << "[money] request failed: " << money.error << "\n";
		m_money[userId] = money;
		return money;
	}
	if (status != 200)
	{
		money.error = "http status " + std::to_string(status);
		if (!body.empty())
			money.error += ": " + body.substr(0, 300);
		std::cerr << "[money] " << money.error << "\n";
		m_money[userId] = money;
		return money;
	}

	rapidjson::Document doc;
	doc.Parse(body.c_str());
	if (doc.HasParseError() || !doc.IsObject())
	{
		money.error = "invalid JSON response";
		std::cerr << "[money] " << money.error << ": " << body.substr(0, 300) << "\n";
		m_money[userId] = money;
		return money;
	}

	if (doc.HasMember("code"))
	{
		const auto& code = doc["code"];
		if (code.IsInt() && code.GetInt() != 1)
		{
			money.error = "api code " + std::to_string(code.GetInt());
			if (doc.HasMember("msg") && doc["msg"].IsString())
				money.error += ": " + std::string(doc["msg"].GetString());
			std::cerr << "[money] " << money.error << "\n";
			m_money[userId] = money;
			return money;
		}
	}

	const rapidjson::Value* data = &doc;
	if (doc.HasMember("data") && doc["data"].IsObject())
		data = &doc["data"];

	auto readInt64 = [data](const char* name, long long& out) {
		if (!data->HasMember(name))
			return;
		const auto& value = (*data)[name];
		if (value.IsInt64())
			out = value.GetInt64();
		else if (value.IsInt())
			out = value.GetInt();
		else if (value.IsUint64())
			out = static_cast<long long>(value.GetUint64());
	};

	readInt64("diamonds", money.diamonds);
	readInt64("gDiamonds", money.gDiamonds);
	readInt64("golds", money.golds);

	// The response is only considered loaded when the balance object was
	// actually present; an empty success object is treated as malformed.
	if (!data->HasMember("diamonds") && !data->HasMember("gDiamonds") && !data->HasMember("golds"))
	{
		money.error = "response has no money fields";
		std::cerr << "[money] " << money.error << "\n";
		m_money[userId] = money;
		return money;
	}

	money.loaded = true;
	std::cout << "[money] user " << userId << " diamonds=" << money.diamonds
		<< " gDiamonds=" << money.gDiamonds << " golds=" << money.golds << "\n";
	m_money[userId] = money;
	return money;
}

PlayerMoney ServerScriptHost::cachedMoney(std::uint64_t userId) const
{
	const auto it = m_money.find(userId);
	return it == m_money.end() ? PlayerMoney() : it->second;
}

void ServerScriptHost::setBoolPref(const std::string& key, bool value)
{
	m_boolPrefs[key] = value;
}

bool ServerScriptHost::getBoolPref(const std::string& key) const
{
	const auto it = m_boolPrefs.find(key);
	return it != m_boolPrefs.end() && it->second;
}

void ServerScriptHost::setIntPref(const std::string& key, long long value)
{
	m_intPrefs[key] = value;
}

long long ServerScriptHost::getIntPref(const std::string& key) const
{
	const auto it = m_intPrefs.find(key);
	return it == m_intPrefs.end() ? 0 : it->second;
}

void ServerScriptHost::setFloatPref(const std::string& key, double value)
{
	m_floatPrefs[key] = value;
}

double ServerScriptHost::getFloatPref(const std::string& key) const
{
	const auto it = m_floatPrefs.find(key);
	return it == m_floatPrefs.end() ? 0.0 : it->second;
}

void ServerScriptHost::setStringPref(const std::string& key, const std::string& value)
{
	m_stringPrefs[key] = value;
}

std::string ServerScriptHost::getStringPref(const std::string& key) const
{
	const auto it = m_stringPrefs.find(key);
	return it == m_stringPrefs.end() ? std::string() : it->second;
}
