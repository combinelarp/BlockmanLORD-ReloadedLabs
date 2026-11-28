/********************************************************************
filename:  PacketCodec.hpp
purpose:   Wire-format compatibility for the 2020 protocol.

Verified against the 2020 reference:
  Logic/Src/Network/RaknetSession.h  (framing / batching constants)
  Logic/Src/Network/protocol/Serializer.h (varint + zig-zag primitives)
  Logic/Src/Network/protocol/DataPacket.h (packet ids and channels)

A RakNet user message is:
    [ID_USER_PACKET_ENUM + 1][varint pid][encoded payload]...
Each packet id is a 7-bit varint (Serializer::write(ui16)), immediately
followed by the packet's own encoded members. There is deliberately no
length prefix; the receiver decodes members sequentially, exactly like
RaknetInstance::handleNormalData does.
*********************************************************************/
#ifndef BLORD_COMPAT_PACKET_CODEC_HPP
#define BLORD_COMPAT_PACKET_CODEC_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace RakNet { class BitStream; }
class DataPacket;

namespace blord::compat
{
	inline constexpr int kMaxChannels = 6;      // RaknetSession::MAX_CHANNEL
	inline constexpr int kMaxMessageSize = 450; // RaknetSession::MAX_MESSAGE_SIZE

	struct OutboundMessage
	{
		int channel = 0;
		std::vector<std::uint8_t> data; // begins with ID_NORMAL_DATA
	};

	class PacketCodec
	{
	public:
		// pid (varint) followed by payload, i.e. one frame body.
		static std::vector<std::uint8_t> encode(const DataPacket& packet);
		static bool encode(const DataPacket& packet, std::vector<std::uint8_t>& out, std::string* error = nullptr);

		// Reads the next packet id from a stream that is positioned at a frame
		// boundary. Returns false on end-of-stream / malformed varint.
		static bool readPacketId(RakNet::BitStream& stream, std::uint16_t& id);

		// Decodes the payload of a packet whose id has just been read.
		static bool decodeBody(RakNet::BitStream& stream, DataPacket& packet);
	};

	// Mirrors RaknetSession::sendPacket buffering: per-channel accumulation,
	// flushing a channel when adding a frame would exceed the MTU budget.
	class ChannelBatcher
	{
	public:
		std::vector<OutboundMessage> append(const DataPacket& packet);
		std::vector<OutboundMessage> flush();
		std::vector<OutboundMessage> flushChannel(int channel);
		bool empty() const;

	private:
		std::array<std::vector<std::uint8_t>, kMaxChannels> m_buffers;
	};
}

#endif // BLORD_COMPAT_PACKET_CODEC_HPP
