/********************************************************************
filename:  EngineRuntime.hpp
purpose:   Headless bootstrap for the shared Engine-10096 core.

The 2020 server called Root::initialize(), which brings up the renderer,
GUI, audio and actor subsystems. Engine-10096 added Root::initialize_mini()
but that variant does not create the archive/resource stack. This adapter
builds the smallest correct resource stack the legacy logic needs:
Log -> ArchiveManager -> FileSystemArchiveFactory -> ResourceGroupManager,
and tears it down in reverse order.
*********************************************************************/
#ifndef BLORD_COMPAT_ENGINE_RUNTIME_HPP
#define BLORD_COMPAT_ENGINE_RUNTIME_HPP

#include <filesystem>
#include <string>
#include <vector>

namespace LORD
{
	class ArchiveManager;
	class FileSystemArchiveFactory;
	class ResourceGroupManager;
	class Root;
}

namespace blord::compat
{
	class EngineRuntime
	{
	public:
		struct Config
		{
			std::filesystem::path rootPath;              // contains ./Media
			std::filesystem::path mediaPath;             // actual ./Media directory
			std::filesystem::path logConfigFile = "LordLog.cfg";
			bool clientMode = false;
			bool forceLogAppend = false;
		};

		EngineRuntime() = default;
		~EngineRuntime();

		EngineRuntime(const EngineRuntime&) = delete;
		EngineRuntime& operator=(const EngineRuntime&) = delete;

		bool initialize(const Config& cfg, std::string* error = nullptr);
		void shutdown();

		bool isInitialized() const { return m_initialized; }
		const Config& config() const { return m_config; }

		// Resource access through the engine's ResourceGroupManager.
		bool resourceExists(const std::string& resourceName) const;
		bool readResource(const std::string& resourceName, std::string& out, std::string* error = nullptr) const;
		std::vector<std::string> listResources(const std::string& group = std::string()) const;

		LORD::ResourceGroupManager* resourceManager() const { return m_resourceGroupManager; }

		// Applies the discovered root path to the engine's global Root config
		// factory, for subsystems that still go through Root::Instance().
		void applyRootConfig(bool clientMode) const;

	private:
		Config m_config;
		bool m_initialized = false;

		LORD::ArchiveManager* m_archiveManager = nullptr;
		LORD::FileSystemArchiveFactory* m_fileSystemFactory = nullptr;
		LORD::ResourceGroupManager* m_resourceGroupManager = nullptr;
		LORD::Root* m_root = nullptr;
		bool m_ownsLog = false;
		bool m_ownsArchiveManager = false;
		bool m_ownsResourceManager = false;
		bool m_ownsRoot = false;
	};
}

#endif // BLORD_COMPAT_ENGINE_RUNTIME_HPP
