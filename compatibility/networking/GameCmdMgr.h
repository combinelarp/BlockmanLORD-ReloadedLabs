/********************************************************************
filename:  GameCmdMgr.h
purpose:   Chat command manager for /pangu commands in compatibility server.
********************************************************************/
#pragma once

#include <map>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <cstdint>

class DataPacket;

namespace blord::compat
{

class GameCmdMgr
{
public:
    struct CmdCfg
    {
        int argsNum;
        std::function<bool(const std::string& playerName, std::uint64_t rakssid, const std::vector<std::string>& args)> func;
    };

    using GameCmdMap = std::map<std::string, CmdCfg>;

    using PacketSender = std::function<void(std::shared_ptr<DataPacket>, std::uint64_t)>;

    static void init();
    	static bool consumeCmd(std::uint64_t rakssid, const std::string& playerName, const std::string& msg, int entityState, int entityId);
    static void setCmdUsable(bool canUse) { m_useCmd = canUse; }

    // The network layer installs this so commands can send real S2C packets
    // (teleport, debug feedback) instead of only logging.
    static void setPacketSender(PacketSender sender) { m_sender = std::move(sender); }

    // Used by the command implementations to reply to the requesting player.
    static void sendTo(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid);
    static void sendDebugString(std::uint64_t rakssid, const std::string& text);
    static void sendChatTo(std::uint64_t rakssid, const std::string& playerName, const std::string& text);

private:
    static GameCmdMap m_cmdMap;
    static bool m_useCmd;
    static std::string CMD_STARTER;
    static PacketSender m_sender;
};

}
