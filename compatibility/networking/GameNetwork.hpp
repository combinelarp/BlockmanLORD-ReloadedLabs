/********************************************************************
filename:  GameNetwork.hpp
purpose:   RakNet game-server network layer for the BlockmanLORD GameServer.

Wraps the 2020 logic's RaknetInstance so the server can accept connections
from a 2023 client, decode incoming C2S packets (engine version, login, ...)
and send S2C responses (version check, login result, game info).

The wire format is the verified 2020 protocol:
    RakNet user message [ID_NORMAL_DATA][varint pid][Serializer payload]
See compatibility/networking/PacketCodec.hpp for the framing contract.

This layer is intentionally small: it handles the connection/login handshake
and dispatches arbitrary C2S packet ids to caller-registered handlers. Full
gameplay rooms (World, RoomManager, EntityPlayerMP, ...) are not part of this
build and are left for later integration.
*********************************************************************/
#ifndef BLORD_COMPAT_GAME_NETWORK_HPP
#define BLORD_COMPAT_GAME_NETWORK_HPP

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

class DataPacket;

namespace blord::compat
{

class GameNetwork
{
public:
	using PacketHandler = std::function<void(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid)>;

	GameNetwork();
	~GameNetwork();

	GameNetwork(const GameNetwork&) = delete;
	GameNetwork& operator=(const GameNetwork&) = delete;

	// Start listening for client connections. Returns false on failure.
	bool listen(const std::string& ip, std::uint16_t port, int maxSessions = 500);

	// Stop listening and close all sessions.
	void close();

	// Send an encoded S2C packet to a connected client.
	void send(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid);

	// Register a handler for a C2S packet id. The handler runs on the
	// RakNet network thread; keep it fast and avoid blocking.
	void registerHandler(std::uint16_t pid, PacketHandler handler);

	// Whether listen() succeeded and the socket is open.
	bool isListening() const { return m_listening; }

	// RaknetInstance runs its own network thread and invokes the receive
	// callback directly, so there is no poll() to call.

private:
   struct Impl;

	void handleLogin(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid);
	void handleChat(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid);
	void handlePlayerMovement(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid);
	// Sends SpawnPlayer + UserAttr for every other player to one session, and
	// this session's player to everyone else. Used on login and re-run when the
	// client proves it is in the world (first movement packet).
	void syncPlayersToSession(std::uint64_t rakssid);
	void handlePlayerRotation(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid);
	void handlePlayerMovementInput(std::shared_ptr<DataPacket> packet, std::uint64_t rakssid);

	bool m_listening = false;
  std::unique_ptr<Impl> m_impl;
};

}

#endif // BLORD_COMPAT_GAME_NETWORK_HPP
