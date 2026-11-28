/********************************************************************
filename:  GameCmdMgr.cpp
purpose:   Chat command manager for /pangu commands in compatibility server.
********************************************************************/
#include "GameCmdMgr.h"
#include "Core.h"
#include "Network/protocol/DataPacket.h"
#include "Network/protocol/C2SPackets.h"
#include "Network/protocol/S2CPackets1.h"
#include "Network/protocol/S2CPackets2.h"
#include "Network/protocol/S2CPackets3.h"
#include "Network/protocol/S2CPackets5.h"
#include "Network/NetworkDefine.h"
#include "GameNetwork.hpp"
#include "Setting/LogicSetting.h"
#include <cmath>
#include <cstring>
#include <iostream>
#include <sstream>

namespace blord::compat
{

// Entity id of the player the command currently runs for. Set by consumeCmd
// from the per-session id handed out on login, so teleport / attribute packets
// target the right entity when several clients are connected.
static int g_localPlayerEntityId = 1;

std::string GameCmdMgr::CMD_STARTER = "/pangu";
GameCmdMgr::GameCmdMap GameCmdMgr::m_cmdMap;
bool GameCmdMgr::m_useCmd = true;
GameCmdMgr::PacketSender GameCmdMgr::m_sender;

void GameCmdMgr::sendTo(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid)
{
	if (m_sender && packet)
		m_sender(std::move(packet), rakssid);
}

void GameCmdMgr::sendDebugString(std::uint64_t rakssid, const std::string& text)
{
	auto packet = std::make_shared<S2CPacketDebugString>();
	packet->debugString = LORD::String(text.c_str());
	sendTo(packet, rakssid);
}

// Sends a server chat line to one player. m_chatType = 1 selects
// ChatComponentString (the same value the reference ServerPacketSender uses),
// and sendId is the local player id so the client resolves the speaker name
// from its player cache instead of showing "<>:".
void GameCmdMgr::sendChatTo(std::uint64_t rakssid, const std::string& playerName, const std::string& text)
{
	auto packet = std::make_shared<S2CPacketChatString>(BLOCKMAN::void_value);
	packet->m_chatType = 1;
	packet->m_chatComponent = std::make_shared<ChatComponentString>(
		g_localPlayerEntityId,
		LORD::String(text.c_str()),
		LORD::String(playerName.c_str()));
	sendTo(packet, rakssid);
}

// Helper to split a string by spaces
static std::vector<std::string> split(const std::string& s)
{
    std::vector<std::string> result;
    std::istringstream iss(s);
    std::string token;
    while (iss >> token)
        result.push_back(token);
    return result;
}

// Parses "on"/"off" (also accepts 1/0, true/false).
static bool parseOnOff(const std::string& value, bool& out)
{
    if (value == "on" || value == "1" || value == "true")
    {
        out = true;
        return true;
    }
    if (value == "off" || value == "0" || value == "false")
    {
        out = false;
        return true;
    }
    return false;
}

static void logCmd(const std::string& playerName, const std::string& what)
{
    std::cout << "[/pangu] " << playerName << ": " << what << std::endl;
}

// /pangu tp x y z - teleport player to position
static bool cmdTeleport(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    if (args.size() < 3)
        return false;

    float x = std::stof(args[0]);
    float y = std::stof(args[1]);
    float z = std::stof(args[2]);

    logCmd(playerName, "tp " + args[0] + " " + args[1] + " " + args[2]);

    // EntityPlayerMP::setPositionAndUpdate() sends S2CPacketEntityTeleport with
    // fixed-point coordinates (position * 32).
    auto teleport = std::make_shared<S2CPacketEntityTeleport>(
        g_localPlayerEntityId,
        static_cast<int>(std::floor(x * 32.0f)),
        static_cast<int>(std::floor(y * 32.0f)),
        static_cast<int>(std::floor(z * 32.0f)),
        0.0f,
        0.0f);
    GameCmdMgr::sendTo(teleport, rakssid);
    GameCmdMgr::sendChatTo(rakssid, playerName,
        "[pangu] teleported to " + args[0] + " " + args[1] + " " + args[2]);
    return true;
}

// /pangu ai itemId count - add item to player
static bool cmdAddItem(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    if (args.size() < 2)
        return false;

    int itemId = std::stoi(args[0]);
    int count = std::stoi(args[1]);

    logCmd(playerName, "ai " + std::to_string(itemId) + " " + std::to_string(count));
    // There is no inventory model on the compatibility server yet, so the item
    // cannot be put into the player's inventory. Say so instead of silently
    // doing nothing.
    GameCmdMgr::sendChatTo(rakssid, playerName,
        "[pangu] ai " + std::to_string(itemId) + " " + std::to_string(count) +
        " - inventory is not implemented on this server yet");
    return true;
}

// /pangu enchant id level - enchant current item
static bool cmdEnchant(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    if (args.size() < 2)
        return false;

    int id = std::stoi(args[0]);
    int level = std::stoi(args[1]);

    logCmd(playerName, "enchant " + std::to_string(id) + " " + std::to_string(level));
    GameCmdMgr::sendChatTo(rakssid, playerName,
        "[pangu] enchant needs the inventory system, which this server does not have yet");
    return true;
}

// /pangu set_world_time day|night|time - set world time
static bool cmdSetWorldTime(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    if (args.size() < 1)
        return false;

    // Same values the 2020 reference GameCmdMgr::setWorldTime() uses.
    long long time = 0;
    if (args[0] == "day")
        time = 6000;
    else if (args[0] == "night")
        time = 18000;
    else
        time = std::stoll(args[0]);

    logCmd(playerName, "set_world_time " + std::to_string(time));

    auto packet = std::make_shared<S2CPacketSyncWorldTime>();
    packet->time = static_cast<i64>(time);
    GameCmdMgr::sendTo(packet, rakssid);
    GameCmdMgr::sendChatTo(rakssid, playerName,
        "[pangu] world time set to " + std::to_string(time));
    return true;
}

// /pangu set_watch_mode on|off - toggle watch mode
static bool cmdSetWatchMode(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    if (args.size() < 1)
        return false;

    bool isWatchMode = false;
    if (!parseOnOff(args[0], isWatchMode))
        return false;

    logCmd(playerName, std::string("set_watch_mode ") + (isWatchMode ? "on" : "off"));

    auto packet = std::make_shared<S2CPacketSetWatchMode>();
    packet->playerId = g_localPlayerEntityId;
    packet->isWatchMode = isWatchMode ? 1 : 0;
    GameCmdMgr::sendTo(packet, rakssid);
    GameCmdMgr::sendChatTo(rakssid, playerName,
        std::string("[pangu] watch mode ") + (isWatchMode ? "on" : "off"));
    return true;
}

// /pangu set_allow_flying on|off - toggle flying
static bool cmdSetAllowFlying(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    if (args.size() < 1)
        return false;

    bool allowFlying = false;
    if (!parseOnOff(args[0], allowFlying))
        return false;

    logCmd(playerName, std::string("set_allow_flying ") + (allowFlying ? "on" : "off"));

    auto packet = std::make_shared<S2CPacketSetAllowFlying>();
    packet->allowFlying = allowFlying ? 1 : 0;
    GameCmdMgr::sendTo(packet, rakssid);
    GameCmdMgr::sendChatTo(rakssid, playerName,
        std::string("[pangu] allow flying ") + (allowFlying ? "on" : "off"));
    return true;
}

// /pangu setMaxHp hp - set max HP
static bool cmdSetMaxHp(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    if (args.size() < 1)
        return false;

    float hp = std::stof(args[0]);

    logCmd(playerName, "setMaxHp " + args[0]);

    auto packet = std::make_shared<S2CPacketChangeMaxHealth>();
    packet->entityId = g_localPlayerEntityId;
    packet->health = hp;
    packet->singleMaxHealth = false;
    GameCmdMgr::sendTo(packet, rakssid);
    GameCmdMgr::sendChatTo(rakssid, playerName,
        "[pangu] max health set to " + args[0]);
    return true;
}

// /pangu cw weatherType - change weather
static bool cmdChangeWeather(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    if (args.size() < 1)
        return false;

    int weatherType = std::stoi(args[0]);

    logCmd(playerName, "cw " + std::to_string(weatherType));

    auto packet = std::make_shared<S2CPacketSyncGameWeather>();
    packet->weatherType = weatherType;
    GameCmdMgr::sendTo(packet, rakssid);
    GameCmdMgr::sendChatTo(rakssid, playerName,
        "[pangu] weather set to " + std::to_string(weatherType));
    return true;
}

// Commands that need world / entity infrastructure the compatibility server does
// not have yet. They still answer the player so a command never looks ignored.
static bool replyUnavailable(const std::string& name, const std::string& playerName,
    std::uint64_t rakssid, const std::vector<std::string>&)
{
    logCmd(playerName, name);
    GameCmdMgr::sendChatTo(rakssid, playerName,
        "[pangu] " + name + " needs the world/entity system, which this server does not have yet");
    return true;
}

// /pangu set_model type value - set player model (hair/face/etc)
static bool cmdSetModel(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    if (args.size() < 2)
        return false;
    return replyUnavailable("set_model", playerName, rakssid, args);
}

// /pangu get_block x y z - get block info at position
static bool cmdGetBlock(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    if (args.size() < 3)
        return false;
    return replyUnavailable("get_block", playerName, rakssid, args);
}

// /pangu ae type - add entity at player position
static bool cmdAddEntity(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    if (args.size() < 1)
        return false;
    return replyUnavailable("ae", playerName, rakssid, args);
}

// /pangu setb x y z id - set block at position
static bool cmdSetBlock(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    if (args.size() < 4)
        return false;
    return replyUnavailable("setb", playerName, rakssid, args);
}

// /pangu sp - start plane
static bool cmdStartPlane(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    return replyUnavailable("sp", playerName, rakssid, args);
}

// /pangu ch x y z xImage zImage create - create/destroy house
static bool cmdCreateHouse(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    return replyUnavailable("ch", playerName, rakssid, args);
}

// /pangu fb x1 y1 z1 x2 y2 z2 id meta - fill blocks
static bool cmdFillBlock(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    return replyUnavailable("fb", playerName, rakssid, args);
}

// /pangu cm - create map
static bool cmdCreateMap(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    return replyUnavailable("cm", playerName, rakssid, args);
}

// /pangu addexp exp - add experience
static bool cmdAddExp(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    return replyUnavailable("addexp", playerName, rakssid, args);
}

// /pangu addrune runeId count - add runes
static bool cmdAddRune(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    return replyUnavailable("addrune", playerName, rakssid, args);
}

// /pangu AM1049 - add monster g1049
static bool cmdAddMonster1049(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    return replyUnavailable("AM1049", playerName, rakssid, args);
}

// /pangu killself - kill self
static bool cmdKillSelf(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)
{
    return replyUnavailable("killself", playerName, rakssid, args);
}

void GameCmdMgr::init()
{
    m_cmdMap["tp"] = { 3, &cmdTeleport };
    m_cmdMap["ai"] = { 2, &cmdAddItem };
    m_cmdMap["enchant"] = { 2, &cmdEnchant };
    m_cmdMap["set_world_time"] = { 1, &cmdSetWorldTime };
    m_cmdMap["set_watch_mode"] = { 1, &cmdSetWatchMode };
    m_cmdMap["set_allow_flying"] = { 1, &cmdSetAllowFlying };
    m_cmdMap["set_model"] = { 2, &cmdSetModel };
    m_cmdMap["get_block"] = { 3, &cmdGetBlock };
    m_cmdMap["ae"] = { 1, &cmdAddEntity };
    m_cmdMap["setb"] = { 4, &cmdSetBlock };
    m_cmdMap["sp"] = { 0, &cmdStartPlane };
    m_cmdMap["ch"] = { 6, &cmdCreateHouse };
    m_cmdMap["fb"] = { 8, &cmdFillBlock };
    // NOTE: shutdown command is intentionally NOT included
    m_cmdMap["cm"] = { 0, &cmdCreateMap };
    m_cmdMap["addexp"] = { 0, &cmdAddExp };
    m_cmdMap["addrune"] = { 0, &cmdAddRune };
    m_cmdMap["AM1049"] = { 0, &cmdAddMonster1049 };
    m_cmdMap["killself"] = { 0, &cmdKillSelf };
    m_cmdMap["cw"] = { 1, &cmdChangeWeather };
    m_cmdMap["setMaxHp"] = { 1, &cmdSetMaxHp };
}

bool GameCmdMgr::consumeCmd(std::uint64_t rakssid, const std::string& playerName, const std::string& msg, int entityState, int entityId)
{
	if (!m_useCmd)
		return false;

	g_localPlayerEntityId = entityId;

	// Match the reference StringUtil::StartWith(msg, CMD_STARTER, false):
	// case-insensitive, and tolerate leading whitespace the client may keep.
	const std::string::size_type first = msg.find_first_not_of(" \t\r\n");
	if (first == std::string::npos)
		return false;
	const std::string text = msg.substr(first);
	if (text.size() < CMD_STARTER.size())
		return false;
	if (_strnicmp(text.c_str(), CMD_STARTER.c_str(), CMD_STARTER.size()) != 0)
		return false;

    auto arr = split(text);
    if (arr.size() < 2)
    {
        std::cout << "GameCmdMgr: \"/pangu\" command used by player " << playerName
                  << " without a sub-command" << std::endl;
        return false;
    }

    if (_stricmp(arr[0].c_str(), CMD_STARTER.c_str()) != 0)
        return false;

    std::cout << "GameCmdMgr: \"/pangu\" command used by player " << playerName << ": " << text << std::endl;

	std::string cmdName = arr[1];
	auto it = m_cmdMap.find(cmdName);
	if (it == m_cmdMap.end())
	{
		sendChatTo(rakssid, playerName, "[pangu] unknown command \"" + cmdName + "\"");
		return true;
	}

	if (arr.size() < static_cast<size_t>(it->second.argsNum + 2))
	{
		sendChatTo(rakssid, playerName,
			"[pangu] " + cmdName + " needs " + std::to_string(it->second.argsNum) + " argument(s)");
		return true;
	}

	// Check permissions for disableFly, setModel, heal
	if (cmdName == "disableFly" && entityState != 7 && entityState != 8)
	{
		std::cout << "GameCmdMgr: skip \"disableFly\" - entityState=" << entityState << " (needs 7 or 8)" << std::endl;
		return false;
	}
	if (cmdName == "setModel" && entityState != 7)
	{
		std::cout << "GameCmdMgr: skip \"setModel\" - entityState=" << entityState << " (needs 7)" << std::endl;
		return false;
	}
	if (cmdName == "heal" && entityState != 7)
	{
		std::cout << "GameCmdMgr: skip \"heal\" - entityState=" << entityState << " (needs 7)" << std::endl;
		return false;
	}
	if (cmdName == "killself" && entityState != 7)
	{
		std::cout << "GameCmdMgr: skip \"killself\" - entityState=" << entityState << " (needs 7)" << std::endl;
		return false;
	}

	        std::vector<std::string> args(arr.begin() + 2, arr.end());
    return it->second.func(playerName, rakssid, args);
}

}
