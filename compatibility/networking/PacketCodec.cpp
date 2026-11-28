#include "PacketCodec.hpp"

#include "Network/protocol/DataPacket.h"
#include "Network/protocol/Serializer.h"
#include "raknet/include/BitStream.h"
#include "raknet/include/MessageIdentifiers.h"

#include <cstring>
#include <stdexcept>
#include <string>

namespace blord::compat
{
	namespace
	{
		constexpr std::uint8_t kNormalData = static_cast<std::uint8_t>(ID_USER_PACKET_ENUM + 1);
	}

	std::vector<std::uint8_t> PacketCodec::encode(const DataPacket& packet)
	{
		RakNet::BitStream stream;
		Serializer::write(packet.pid(), &stream);
		packet.encode(&stream);

		std::vector<std::uint8_t> out(stream.GetNumberOfBytesUsed());
		if (!out.empty())
			std::memcpy(out.data(), stream.GetData(), out.size());
		return out;
	}

	bool PacketCodec::encode(const DataPacket& packet, std::vector<std::uint8_t>& out, std::string* error)
	{
		try
		{
			out = encode(packet);
			return true;
		}
		catch (const std::exception& e)
		{
			if (error)
				*error = e.what();
			out.clear();
			return false;
		}
		catch (...)
		{
			if (error)
				*error = "PacketCodec::encode: unknown failure";
			out.clear();
			return false;
		}
	}

	bool PacketCodec::readPacketId(RakNet::BitStream& stream, std::uint16_t& id)
	{
		try
		{
			Serializer::read(id, &stream);
			return true;
		}
		catch (...)
		{
			return false;
		}
	}

	bool PacketCodec::decodeBody(RakNet::BitStream& stream, DataPacket& packet)
	{
		try
		{
			packet.decode(&stream);
			return true;
		}
		catch (...)
		{
			return false;
		}
	}

	std::vector<OutboundMessage> ChannelBatcher::append(const DataPacket& packet)
	{
		std::vector<OutboundMessage> flushed;

		const int channel = packet.channel();
		if (channel < 0 || channel >= kMaxChannels)
			throw std::out_of_range("ChannelBatcher: channel out of range");

		std::vector<std::uint8_t> frame = PacketCodec::encode(packet);
		auto& buffer = m_buffers[static_cast<size_t>(channel)];

		if (buffer.size() + frame.size() > static_cast<size_t>(kMaxMessageSize) && !buffer.empty())
		{
			auto pending = flushChannel(channel);
			flushed.insert(flushed.end(), pending.begin(), pending.end());
		}

		if (buffer.empty())
			buffer.push_back(kNormalData);
		buffer.insert(buffer.end(), frame.begin(), frame.end());
		return flushed;
	}

	std::vector<OutboundMessage> ChannelBatcher::flush()
	{
		std::vector<OutboundMessage> out;
		for (int channel = 0; channel < kMaxChannels; ++channel)
		{
			auto pending = flushChannel(channel);
			out.insert(out.end(), pending.begin(), pending.end());
		}
		return out;
	}

	std::vector<OutboundMessage> ChannelBatcher::flushChannel(int channel)
	{
		std::vector<OutboundMessage> out;
		if (channel < 0 || channel >= kMaxChannels)
			return out;

		auto& buffer = m_buffers[static_cast<size_t>(channel)];
		if (buffer.empty())
			return out;

		OutboundMessage message;
		message.channel = channel;
		message.data = std::move(buffer);
		buffer.clear();
		out.push_back(std::move(message));
		return out;
	}

	bool ChannelBatcher::empty() const
	{
		for (const auto& buffer : m_buffers)
			if (!buffer.empty())
				return false;
		return true;
	}
}
