/********************************************************************
filename:  blord_server.cpp
purpose:   BlockmanLORD game server bootstrap.

Replaces the previous console-only placeholder. The server now:
  1. discovers ./Media/ using the legacy cwd convention,
  2. brings up the shared Engine-10096 resource stack,
  3. loads the selected row from Media/Scripts/ScriptSetting.csv
     (game type, plugin name, map path, IP, port, engine version),
  4. resolves the map directory and installs it as the engine map path,
  5. initializes the legacy world/item registries used by
     Server::initializeWorldModule() in the 2020 reference,
  6. verifies the legacy wire format round-trip,
  7. runs a small console lifecycle that shuts everything down in order.
*********************************************************************/
#include "blord_server.hpp"

#include "ServerScriptHost.hpp"
#include "api/EngineRuntime.hpp"
#include "filesystem/MediaPath.hpp"
#include "networking/PacketCodec.hpp"
#include "networking/GameCmdMgr.h"

#include "Block/BlockManager.h"
#include "Entity/Attributes.h"
#include "Entity/DamageSource.h"
#include "Entity/Enchantment.h"
#include "Entity/EntityLivingBase.h"
#include "GameVersionDefine.h"
#include "Item/Item.h"
#include "Item/Items.h"
#include "Item/Potion.h"
#include "Item/PotionManager.h"
#include "Misc/IdMapping.h"
#include "Network/NetworkDefine.h"
#include "Object/Root.h"
#include "Object/Time.h"
#include "Resource/ResourceGroupManager.h"
#include "Script/Setting/ScriptSetting.h"
#include "Setting/CustomArmorSetting.h"
#include "Setting/LogicSetting.h"
#include "TileEntity/TileEntity.h"
#include "Util/Facing.h"

#include "rapidjson/document.h"

#include <cstdlib>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <csignal>
#include <system_error>
#include <thread>
#include <chrono>
#include <vector>

namespace
{
	volatile sig_atomic_t g_shutdownRequested = 0;

	void onSignal(int)
	{
		g_shutdownRequested = 1;
	}

	bool stdinAttached()
	{
		// Interactive mode when stdin is a character device (a terminal or
		// ConsoleHost-backed pipe), otherwise treat it as background.
#ifdef _WIN32
		return _fileno(stdin) != -1 && GetStdHandle(STD_INPUT_HANDLE) != INVALID_HANDLE_VALUE;
#else
		struct stat st;
		if (fstat(STDIN_FILENO, &st) == 0)
			return S_ISCHR(st.st_mode);
		return false;
#endif
	}

	void handleStaticLine(const std::string& line)
	{
		if (line.rfind("money ", 0) == 0)
		{
			const std::string id = line.substr(6);
			const std::uint64_t userId = std::strtoull(id.c_str(), nullptr, 10);
			if (userId == 0)
			{
				std::cout << "usage: money <platformUserId>\n";
				return;
			}
			const PlayerMoney money = ServerScriptHost::instance().loadMoney(userId);
			std::cout << "user=" << userId
				<< " loaded=" << (money.loaded ? "yes" : "no")
				<< " diamonds=" << money.diamonds
				<< " gDiamonds=" << money.gDiamonds
				<< " golds=" << money.golds;
			if (!money.error.empty())
				std::cout << " error=" << money.error;
			std::cout << "\n";
			return;
		}
		if (line.rfind("lua ", 0) == 0)
		{
			std::string luaError;
			const std::string path = line.substr(4);
			if (ServerScriptHost::instance().runLuaFile(path, &luaError))
				std::cout << "lua ok: " << path << "\n";
			else
				std::cout << "lua failed: " << luaError << "\n";
			return;
		}
		std::cout << "unknown command (try help)\n";
	}

} // namespace

namespace
{
	struct ServerOptions
	{
		std::string name = "BlockmanLORD";
		std::string mapId = "m1000";
		unsigned short port = 19132;
		unsigned int maxPlayers = 20;
		std::string dataServerUrl;
		std::string webSecret;
	};

	ServerOptions readOptions()
	{
		// The previous placeholder wrote name/server to config.txt. Keep that
		// readable so existing deployments do not break.
		ServerOptions options;
		std::ifstream in("config.txt");
		if (in)
		{
			std::string name, server;
			if (std::getline(in, name) && std::getline(in, server))
			{
				if (!name.empty())
					options.name = name;
				if (!server.empty())
					options.mapId = server;
			}
		}

		// Original server main() read serverConfig.json; keep the same keys for
		// the data-server (money API) address and the HTTP signing secret.
		std::ifstream json("serverConfig.json");
		if (json)
		{
			std::stringstream buffer;
			buffer << json.rdbuf();
			rapidjson::Document doc;
			doc.Parse(buffer.str().c_str());
			if (!doc.HasParseError() && doc.IsObject())
			{
				if (doc.HasMember("blockymodsRewardAddr") && doc["blockymodsRewardAddr"].IsString())
					options.dataServerUrl = doc["blockymodsRewardAddr"].GetString();
				if (doc.HasMember("dataServerUrl") && doc["dataServerUrl"].IsString())
					options.dataServerUrl = doc["dataServerUrl"].GetString();
				if (doc.HasMember("webSecret") && doc["webSecret"].IsString())
					options.webSecret = doc["webSecret"].GetString();
			}
			else
			{
				std::cerr << "WARN: serverConfig.json could not be parsed; money API is disabled.\n";
			}
		}
		return options;
	}

	std::string joinPath(const std::string& left, const std::string& right)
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

	std::string replaceAll(std::string text, const std::string& from, const std::string& to)
	{
		if (from.empty())
			return text;
		std::string::size_type pos = 0;
		while ((pos = text.find(from, pos)) != std::string::npos)
		{
			text.replace(pos, from.size(), to);
			pos += to.size();
		}
		return text;
	}

	bool isDirectory(const std::string& path)
	{
		std::error_code ec;
		return std::filesystem::is_directory(path, ec);
	}

	bool isRegularFile(const std::string& path)
	{
		std::error_code ec;
		return std::filesystem::is_regular_file(path, ec);
	}

	std::string absoluteOrRooted(const std::filesystem::path& root, const std::string& path)
	{
		if (path.empty())
			return std::string();
		const std::filesystem::path candidate(path);
		if (candidate.is_absolute())
			return candidate.lexically_normal().string();
		return (root / candidate).lexically_normal().string();
	}

	// The CSV's GroupDirectory/Name do not always match the shipped script
	// layout (the template row has an empty group). Try the configured path
	// first, then the common legacy locations.
	std::string resolveScriptDir(const std::filesystem::path& root,
		const std::string& configured, const SelectedGame& game)
	{
		std::vector<std::string> candidates;
		auto add = [&](const std::string& value) {
			const std::string full = absoluteOrRooted(root, value);
			if (!full.empty())
				candidates.push_back(full);
		};

		add(configured);
		const std::string base = "Media/Scripts/ServerGame";
		add(joinPath(joinPath(base, game.groupDirectory), game.pluginName));
		add(joinPath(base, game.pluginName));
		add(joinPath(joinPath(base, "Common"), game.pluginName));
		add(joinPath(base, game.gameType));
		add(joinPath(joinPath(base, "Common"), "Debug"));

		for (const std::string& candidate : candidates)
		{
			if (isRegularFile(joinPath(candidate, "ScriptMain.lua")))
				return candidate;
		}
		for (const std::string& candidate : candidates)
		{
			if (isDirectory(candidate))
				return candidate;
		}
		return candidates.empty() ? configured : candidates.front();
	}

	// MapName in the new CSV is a full path ("maps/g1000/m1000"), while the
	// 2020 server expected "./map/<gameName>". Accept both layouts.
	std::string resolveMapDir(const std::filesystem::path& root,
		const std::string& mapPath, const std::string& mapName, bool& found)
	{
		std::vector<std::string> candidates;
		auto add = [&](const std::string& value) {
			const std::string full = absoluteOrRooted(root, value);
			if (!full.empty())
				candidates.push_back(full);
		};

		if (!mapPath.empty())
		{
			add(mapPath);
			add(joinPath("Media", mapPath));
		}
		if (!mapName.empty())
		{
			add(joinPath("map", mapName));
			add(joinPath("Media/map", mapName));
			add(joinPath("maps", mapName));
			add(joinPath("Media/maps", mapName));
		}

		for (const std::string& candidate : candidates)
		{
			if (isDirectory(candidate))
			{
				found = true;
				return candidate;
			}
		}
		found = false;
		return candidates.empty() ? std::string() : candidates.front();
	}

	// Mirrors the map setup performed by 2020 Server::init(): publish the map
	// directory through Root, register it as an archive, and load the map's
	// custom block id mappings.
	void applyMapSettings(blord::compat::EngineRuntime& runtime,
		const std::string& mapDir, const std::string& scriptDir)
	{
		if (LORD::Root::Instance())
			LORD::Root::Instance()->setMapPath(LORD::String(mapDir.c_str()));

		if (runtime.isInitialized() && !mapDir.empty())
		{
			runtime.resourceManager()->addResourceLocation(
				LORD::String(mapDir.c_str()), "FileSystem");
			std::cout << "Map resource location: " << mapDir << "\n";
		}

		const std::string idMappings = joinPath(mapDir, "id_mappings.ini");
		if (isRegularFile(idMappings))
		{
			const int result = BLOCKMAN::IdMapping::readConfig(idMappings.c_str());
			std::cout << "Map custom block ids: " << idMappings
				<< " (parse result " << result << ")\n";
		}

		const std::string mapConfig = joinPath(mapDir, "config.yml");
		if (isRegularFile(mapConfig))
			std::cout << "Map config: " << mapConfig << "\n";

		const std::string gameSettingDir = replaceAll(scriptDir, "ServerGame", "GameSetting");
		if (gameSettingDir != scriptDir && isDirectory(gameSettingDir))
			std::cout << "Game settings directory: " << gameSettingDir << "\n";
	}

	void printBanner(const SelectedGame& game)
	{
		std::cout << "BlockmanLORD Server\n"
			<< "Protocol: Engine-10096 / legacy 2020 logic\n"
			<< "Game:    " << (game.pluginName.empty() ? game.gameType : game.pluginName) << "\n"
			<< "Type:    " << game.gameType << "\n"
			<< "Map:     " << (game.mapPath.empty() ? game.mapName : game.mapPath) << "\n"
			<< "Map dir: " << game.mapDir << (game.mapDirFound ? "" : " (NOT FOUND)") << "\n"
			<< "IP:      " << game.serverIp << "\n"
			<< "Port:    " << game.serverPort << " (UDP)\n"
			<< "Engine:  " << game.engineVersion << " (ScriptSetting.csv)\n"
			<< "Copyright (c) 2026 ReloadedLabs\n\n";
	}

	bool verifyProtocol()
	{
		// Real 2020 structure (Network/NetworkDefine.h), encoded with the real
		// legacy Serializer rules (7-bit varints + zig-zag for signed values).
		NETWORK_DEFINE::S2CPacketUpdateBlockInfo source(LORD::Vector3i(12, 64, -7), 0x2AF, 3);
		RakNet::BitStream stream;
		source.netWrite(&stream);

		NETWORK_DEFINE::S2CPacketUpdateBlockInfo decoded;
		RakNet::BitStream reader(stream.GetData(), stream.GetNumberOfBytesUsed(), true);
		decoded.netRead(&reader);

		const bool ok = decoded.x == 12 && decoded.y == 64 && decoded.z == -7 &&
			decoded.getBlockId() == 0x2AF && decoded.getBlockMeta() == 3;
		if (!ok)
		{
			// Diagnostics: shows which field did not survive the round trip.
			std::cout << "protocol self-test mismatch: wrote bytes=" << stream.GetNumberOfBytesUsed()
				<< " bits=" << stream.GetNumberOfBitsUsed() << "\n"
				<< "  expected x=12 y=64 z=-7 blockId=" << 0x2AF << " meta=3\n"
				<< "  decoded  x=" << decoded.x << " y=" << decoded.y << " z=" << decoded.z
				<< " blockId=" << decoded.getBlockId() << " meta=" << decoded.getBlockMeta() << "\n";
		}
		return ok;
	}

	// Item::Item() calls CustomArmorSetting::Instance()->isCustomArmorByItemId(),
	// so the singleton must exist BEFORE Item::initialize() runs. The client /
	// full server bootstrap creates it; the headless server did not, which made
	// Instance() return nullptr and crashed with EXCEPTION_ACCESS_VIOLATION.
	BLOCKMAN::CustomArmorSetting* g_customArmorSetting = nullptr;

	void initializeLegacyWorld()
	{
		if (!BLOCKMAN::CustomArmorSetting::Instance())
			g_customArmorSetting = LordNew BLOCKMAN::CustomArmorSetting();
		// Reads <mapPath>/setting/CustomArmor.csv (mapPath is already set by
		// applyMapSettings). A missing file is fine: the map is then simply
		// treated as having no custom armor.
		if (!BLOCKMAN::CustomArmorSetting::Instance()->loadSetting(false))
			std::cout << "WARN: CustomArmor.csv not loaded (no custom armor for this map)\n";



		// Mirrors the non-asset portion of Server::initializeWorldModule().
		BLOCKMAN::BlockManager::initialize();
		BLOCKMAN::TileEntity::initialize();
		BLOCKMAN::SharedMonsterAttributes::initialize();
		BLOCKMAN::DamageSource::initialize();
		BLOCKMAN::Enchantment::initialize();
		BLOCKMAN::EnchantmentHelper::initialize();
		BLOCKMAN::EntityLivingBase::initialize();
		BLOCKMAN::ToolMaterial::initialize();
		BLOCKMAN::ArmorMaterial::initialize();
		BLOCKMAN::Potion::initialize();
		PotionManager::initialize();
		BLOCKMAN::Item::initialize();
		BLOCKMAN::Facing::initialize();
	}

	void shutdownLegacyWorld()
	{
		BLOCKMAN::Facing::unInitialize();
		BLOCKMAN::Item::unInitialize();
		PotionManager::unInitialize();
		BLOCKMAN::Potion::unInitialize();
		BLOCKMAN::ArmorMaterial::unInitialize();
		BLOCKMAN::ToolMaterial::unInitialize();
		BLOCKMAN::EntityLivingBase::unInitialize();
		BLOCKMAN::EnchantmentHelper::unInitalize();
		BLOCKMAN::Enchantment::unInitialize();
		BLOCKMAN::DamageSource::unInitialize();
		BLOCKMAN::SharedMonsterAttributes::unInitialize();
		BLOCKMAN::BlockManager::unInitialize();

		if (g_customArmorSetting)
		{
			g_customArmorSetting->unloadSetting();
			LordSafeDelete(g_customArmorSetting);
		}
	}

	void printHelp()
	{
		std::cout << "commands: status | map | resources | protocol | scripts | "
			"money <userId> | lua <file> | help | exit\n";
	}
}

ServerApp::ServerApp() = default;
ServerApp::~ServerApp() = default;

int ServerApp::run(int argc, char** argv)
{
	try
	{
		const ServerOptions options = readOptions();

	const char* argv0 = (argc > 0) ? argv[0] : nullptr;
	auto media = blord::compat::locateMedia(argv0);
	if (!media)
	{
		std::cerr << "FATAL: ./Media/ was not found. Set BLORD_MEDIA_ROOT to the game "
			"folder containing Media, or run from the server root.\n";
		return 2;
	}

	std::cout << "Media: " << media->mediaPath << "\n"
		<< "Root : " << media->rootPath << " (" << media->source << ")\n\n";

	blord::compat::EngineRuntime::Config cfg;
	cfg.rootPath = media->rootPath;
	cfg.mediaPath = media->mediaPath;
	cfg.clientMode = false;

	std::string error;
	if (!m_runtime.initialize(cfg, &error))
	{
		std::cerr << "FATAL: engine initialization failed: " << error << "\n";
		return 3;
	}

	if (!m_runtime.resourceExists("Media/engineVersion.json"))
	{
		std::cerr << "FATAL: Media/engineVersion.json missing from the resource index.\n";
		m_runtime.shutdown();
		return 4;
	}

	// The legacy logic resolves most assets relative to the process working
	// directory (".//Media/Scripts/...", "./map/..."). Move to the discovered
	// game root so the original relative paths keep working.
	const std::filesystem::path originalCwd = std::filesystem::current_path();
	{
		std::error_code ec;
		std::filesystem::current_path(media->rootPath, ec);
		if (ec)
			std::cerr << "WARN: could not set working directory to "
			<< media->rootPath << ": " << ec.message() << "\n";
	}

	// Exercise the legacy logic resource path (EngineVersionSetting).
	if (!BLOCKMAN::EngineVersionSetting::loadSetting())
		std::cout << "WARN: legacy EngineVersionSetting could not load engineVersion.json\n";

	// Original server main() called this before building the world; it selects
	// the enabled ServerGame/<group>/<name> script set from ScriptSetting.csv.
	std::cout << "[2/7] Loading ScriptSetting.csv ...\n";
	const std::filesystem::path csvPath =
		std::filesystem::path(media->mediaPath) / "Scripts" / "ScriptSetting.csv";
	const LORD::String configuredScriptPath = BLOCKMAN::ScriptSetting::loadGameScriptDirFromFile(
       LORD::String(csvPath.string().c_str()), LORD::String(""), false);
	const std::string configuredScriptDir = configuredScriptPath.c_str();
	if (configuredScriptDir.empty())
	{
		std::cerr << "FATAL: ScriptSetting did not select an enabled server script directory. "
			"Check " << csvPath.string()
			<< " (GameType/GroupDirectory/Name/Enable).\n";
		m_runtime.shutdown();
		return 6;
	}

	m_game.gameType = BLOCKMAN::ScriptSetting::m_gameType;
	m_game.pluginName = BLOCKMAN::ScriptSetting::m_pluginName;
	m_game.groupDirectory = BLOCKMAN::ScriptSetting::m_groupDirectory;
	m_game.mapName = BLOCKMAN::ScriptSetting::m_mapName;
	m_game.mapPath = BLOCKMAN::ScriptSetting::m_mapPath;
	m_game.serverIp = BLOCKMAN::ScriptSetting::m_serverIp;
	m_game.serverPort = BLOCKMAN::ScriptSetting::m_serverPort;
	m_game.engineVersion = BLOCKMAN::ScriptSetting::m_engineVersion;
	m_game.enable = BLOCKMAN::ScriptSetting::m_enable;
	m_game.remark = BLOCKMAN::ScriptSetting::m_remark;

	const std::string scriptDir = resolveScriptDir(media->rootPath, configuredScriptDir, m_game);
	m_game.mapDir = resolveMapDir(media->rootPath, m_game.mapPath, m_game.mapName,
		m_game.mapDirFound);

	applyMapSettings(m_runtime, m_game.mapDir, scriptDir);
	printBanner(m_game);

	std::cout << "ScriptSetting: " << csvPath.string() << "\n"
		<< "  gameType=" << m_game.gameType
		<< " name=" << m_game.pluginName
		<< " group=" << m_game.groupDirectory
		<< " priority=" << m_game.enable << "\n"
		<< "  mapName=" << m_game.mapName
		<< " mapPath=" << m_game.mapPath
		<< " mapDir=" << m_game.mapDir
		<< (m_game.mapDirFound ? "" : " (NOT FOUND)") << "\n"
		<< "  server=" << m_game.serverIp << ":" << m_game.serverPort
		<< " engineVersion=" << m_game.engineVersion
		<< " remark=" << m_game.remark << "\n"
		<< "  scriptDir=" << scriptDir << "\n";

	// Start the 	RakNet game server so a 2023 client can connect. The IP and
	// port come from the selected ScriptSetting.csv row.
	std::cout << "[4/7] Starting RakNet game network on "
		<< m_game.serverIp << ":" << m_game.serverPort << "...\n";
	m_gameNetwork = std::make_unique<blord::compat::GameNetwork>();
	blord::compat::GameCmdMgr::init();
	if (!m_gameNetwork->listen(m_game.serverIp, static_cast<std::uint16_t>(m_game.serverPort)))
	{
		std::cerr << "FATAL: could not start RakNet game network on "
			<< m_game.serverIp << ":" << m_game.serverPort << "\n";
		m_runtime.shutdown();
		return 8;
	}

	// Keep the server alive between clients. The interactive console path
	// (stdin attached) runs the command loop; the background path (no console)
	// runs until SIGINT/SIGTERM.
	signal(SIGINT, onSignal);
	signal(SIGTERM, onSignal);
	const bool interactive = stdinAttached();
	std::cout << "bootstrap: after signal listen=" << (m_gameNetwork && m_gameNetwork->isListening() ? "yes" : "no")
		<< " interactive=" << interactive << "\n";

	if (m_game.engineVersion != BLOCKMAN::EngineVersionSetting::getEngineVersion())
		std::cout << "WARN: engineVersion mismatch: ScriptSetting.csv="
			<< m_game.engineVersion << " EngineVersionSetting="
			<< BLOCKMAN::EngineVersionSetting::getEngineVersion() << "\n";

	if (!m_game.mapDirFound)
		std::cerr << "WARN: map directory not found; checked relative paths under "
			<< media->rootPath << "\n";

	m_scriptConfig.scriptDir = scriptDir;
	m_scriptConfig.dataServerUrl = options.dataServerUrl;
	if (!options.webSecret.empty())
		m_scriptConfig.webSecret = options.webSecret;
	m_scriptConfig.gameType = m_game.gameType;
	m_scriptConfig.gameName = m_game.pluginName;
	m_scriptConfig.groupDirectory = m_game.groupDirectory;
	m_scriptConfig.mapName = m_game.mapName;
	m_scriptConfig.mapPath = m_game.mapPath;
	m_scriptConfig.mapDir = m_game.mapDir;
	m_scriptConfig.serverIp = m_game.serverIp;
	m_scriptConfig.serverPort = static_cast<int>(m_game.serverPort);
	m_scriptConfig.engineVersion = m_game.engineVersion;
	m_scriptConfig.enable = m_game.enable;
	m_scriptConfig.remark = m_game.remark;
	m_scriptConfig.commonScriptDir =
		(std::filesystem::path(media->mediaPath) / "Scripts" / "ServerGame" / "Common").string();
	m_scriptConfig.baseGameScriptDir =
		(std::filesystem::path(media->mediaPath) / "Scripts" / "BaseGame").string();

	// LogicSetting is a Singleton; the Lua class registration registers
	// LogicSetting::Instance as a Lua global, so BaseMain.lua needs the object
	// to exist before any script runs. Create it here BEFORE Lua init.
	if (!BLOCKMAN::LogicSetting::Instance())
		LordNew BLOCKMAN::LogicSetting();

	std::string scriptError;
	if (!ServerScriptHost::instance().initialize(m_scriptConfig, &scriptError))
	{
		// Non-fatal: the RakNet network stays up so a 2023 client can still
		// connect and complete the login handshake. Game scripts can be added
		// later without restarting the server.
		std::cerr << "WARN: server Lua initialization failed: " << scriptError
			<< " (continuing with network only)\n";
	}
	else
	{
		std::cout << "Server Lua ready.\n";
	}

	LORD::Time serverTime;
	initializeLegacyWorld();
	std::cout << "Legacy world/item registries initialized.\n";

	// The self-test is only a sanity check of the wire format; the RakNet
	// listener is already up, so a mismatch must not take the server down.
	if (!verifyProtocol())
		std::cerr << "WARN: legacy protocol round-trip verification failed (see mismatch above); continuing.\n\n";
	else
		std::cout << "Legacy packet serialization verified.\n\n";

	// Keep the server alive. In an interactive session this is the console
	// command loop; in a background run (no console) it stays up until a
	// signal arrives.
	{
		std::cout << "bootstrap: stdinAttached=" << interactive
			<< " g_shutdownRequested=" << g_shutdownRequested << "\n";
	}
	bool stopping = false;
	if (interactive)
	{
		printHelp();
		std::string line;
		while (!stopping && std::getline(std::cin, line))
		{
			if (line == "exit" || line == "quit")
				stopping = true;
			else if (!line.empty())
				handleStaticLine(line);
		}
	}
	else
	{
		printHelp();
		std::cout << "\n" << "Running headless; send SIGINT/SIGTERM to stop.\n\n";
		while (!stopping && !g_shutdownRequested)
		{
			std::cout << "GameNetwork: uptime listening="
				<< (m_gameNetwork && m_gameNetwork->isListening() ? "yes" : "no")
				<< "\n";
			for (int i = 0; i < 60 && !stopping && !g_shutdownRequested; ++i)
				std::this_thread::sleep_for(std::chrono::seconds(1));
		}
	}

	std::cout << "Shutting down...\n";
	if (m_gameNetwork)
		m_gameNetwork->close();
	ServerScriptHost::instance().shutdown();
	shutdownLegacyWorld();
	m_runtime.shutdown();
	{
		std::error_code ec;
		std::filesystem::current_path(originalCwd, ec);
	}
	return 0;
	}
	catch (const std::exception& e)
	{
		std::cerr << "FATAL: unhandled exception: " << e.what() << "\n";
		return 99;
	}
	catch (...)
	{
		std::cerr << "FATAL: unknown unhandled exception\n";
		return 100;
	}
}