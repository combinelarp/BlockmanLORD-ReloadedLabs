// Self-contained verification for the compatibility layer.
// Returns non-zero on the first failed check.

#include "Core.h"

#include "filesystem/MediaPath.hpp"
#include "api/EngineRuntime.hpp"
#include "networking/PacketCodec.hpp"

#include "Network/NetworkDefine.h"
#include "Network/protocol/DataPacket.h"
#include "Network/protocol/Serializer.h"
#include "raknet/include/BitStream.h"
#include "raknet/include/MessageIdentifiers.h"

#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>

namespace
{
	int g_failures = 0;

	void check(bool condition, const char* what)
	{
		if (!condition)
		{
			std::cerr << "FAIL: " << what << "\n";
			++g_failures;
		}
		else
		{
			std::cout << "ok:   " << what << "\n";
		}
	}

	class TestPacket final : public DataPacket
	{
	public:
		TestPacket() = default;
		TestPacket(std::uint16_t id, int channel, std::string text)
			: m_id(id), m_channel(channel), text(std::move(text)) {}

		std::uint16_t pid() const override { return m_id; }
		int channel() const override { return m_channel; }

		void encode(RakNet::BitStream* stream) const override
		{
			Serializer::write(text, stream);
		}

		void decode(RakNet::BitStream* stream) override
		{
			Serializer::read(text, stream);
		}

		std::string text;

	private:
		std::uint16_t m_id = 0;
		int m_channel = DataPacket::emNormal;
	};

	void testMediaPath()
	{
		check(blord::compat::normalizeResourcePath("Media\\\\Scripts//x.csv") == "Media/Scripts/x.csv",
			"normalizeResourcePath collapses separators");
		check(blord::compat::normalizeResourcePath("/Media/x") == "Media/x",
			"normalizeResourcePath strips leading slash");

		auto media = blord::compat::locateMedia(nullptr);
		check(media.has_value(), "locateMedia finds ./Media from the working directory");
		if (media)
		{
			check(std::filesystem::is_directory(media->mediaPath), "located Media is a directory");
			check(std::filesystem::exists(media->mediaPath / "resource.cfg"), "Media/resource.cfg exists");
		}
	}

	void testSerializerLayout()
	{
		// Verified legacy struct: x,y,z are signed 16-bit, meta/id packed u16.
		NETWORK_DEFINE::S2CPacketUpdateBlockInfo info(LORD::Vector3i(1, -2, 3), 0xABC, 5);
		RakNet::BitStream stream;
		info.netWrite(&stream);

		NETWORK_DEFINE::S2CPacketUpdateBlockInfo decoded;
		RakNet::BitStream readStream(stream.GetData(), stream.GetNumberOfBytesUsed(), true);
		decoded.netRead(&readStream);

		check(decoded.x == 1 && decoded.y == -2 && decoded.z == 3, "block info coordinates round-trip");
		check(decoded.getBlockId() == 0xABC, "block info id round-trips");
		check(decoded.getBlockMeta() == 5, "block info meta round-trips");
		check(readStream.GetNumberOfBytesUsed() == stream.GetNumberOfBytesUsed(), "block info consumes exactly its frame");
	}

	void testPacketCodec()
	{
		TestPacket source(300, DataPacket::emNormal, "hello-compat");
		std::vector<std::uint8_t> frame = blord::compat::PacketCodec::encode(source);
		check(!frame.empty(), "encoded frame is not empty");

		RakNet::BitStream stream(frame.data(), static_cast<unsigned int>(frame.size()), true);
		std::uint16_t id = 0;
		check(blord::compat::PacketCodec::readPacketId(stream, id), "packet id readable");
		check(id == 300, "packet id round-trips (multi-byte varint)");

		TestPacket decodedSource;
		check(blord::compat::PacketCodec::decodeBody(stream, decodedSource), "packet body decodes");
		check(decodedSource.text == "hello-compat", "packet payload round-trips");
	}

	void testBatcher()
	{
		blord::compat::ChannelBatcher batcher;
		auto emitted = batcher.append(TestPacket(69, DataPacket::emNormal, "a"));
		check(emitted.empty(), "first frame is buffered, not flushed");
		check(!batcher.empty(), "batcher reports buffered data");

		auto flushed = batcher.flush();
		check(flushed.size() == 1, "one channel flushed");
		check(flushed[0].channel == DataPacket::emNormal, "flush preserves channel");
		check(!flushed[0].data.empty(), "flush produces bytes");
		check(flushed[0].data[0] == static_cast<std::uint8_t>(ID_USER_PACKET_ENUM + 1), "frame starts with ID_NORMAL_DATA");

		RakNet::BitStream stream(flushed[0].data.data() + 1,
			static_cast<unsigned int>(flushed[0].data.size() - 1), true);
		std::uint16_t id = 0;
		check(blord::compat::PacketCodec::readPacketId(stream, id) && id == 69, "batched frame keeps packet id");
		check(batcher.empty(), "batcher is empty after flush");
	}

	void testEngineRuntime(const std::filesystem::path& root, const std::filesystem::path& media)
	{
		blord::compat::EngineRuntime::Config cfg;
		cfg.rootPath = root;
		cfg.mediaPath = media;
		cfg.clientMode = false;

		blord::compat::EngineRuntime runtime;
		std::string error;
		bool ok = runtime.initialize(cfg, &error);
		check(ok, "EngineRuntime initializes against the shared engine");
		if (!ok)
		{
			std::cerr << "      " << error << "\n";
			return;
		}

		check(runtime.resourceExists("Media/CompatProbe.txt"), "resourceExists finds Media/CompatProbe.txt");
		std::string content;
		check(runtime.readResource("Media/CompatProbe.txt", content, &error), "readResource reads the probe file");
		check(content == "blord-compat-probe\n", "resource content matches");
		runtime.shutdown();
	}
}

int main(int argc, char** argv)
{
	std::filesystem::path root = std::filesystem::current_path();
	if (argc > 1)
		root = std::filesystem::path(argv[1]);

	auto media = blord::compat::locateMedia(argv[0]);
	if (!media)
	{
		std::cerr << "FAIL: no Media directory discovered\n";
		return 2;
	}

	std::cout << "Media root: " << media->rootPath.string() << " (via " << media->source << ")\n";
	std::cout << "Media dir : " << media->mediaPath.string() << "\n\n";

	testMediaPath();
	testSerializerLayout();
	testPacketCodec();
	testBatcher();
	testEngineRuntime(media->rootPath, media->mediaPath);

	if (g_failures == 0)
	{
		std::cout << "\nAll compatibility checks passed.\n";
		return 0;
	}
	std::cerr << "\n" << g_failures << " check(s) failed.\n";
	return 1;
}
