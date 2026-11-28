#include "EngineRuntime.hpp"

#include "filesystem/MediaPath.hpp"

#include "Core.h"
#include "Log/Log.h"
#include "Memory/LordMemory.h"
#include "Object/Root.h"
#include "Resource/ArchiveManager.h"
#include "Resource/FileSystem.h"
#include "Resource/ResourceGroupManager.h"

#include <fstream>
#include <iterator>

namespace
{
	std::string toStd(const LORD::String& value)
	{
		return std::string(value.c_str());
	}
}

namespace blord::compat
{
	EngineRuntime::~EngineRuntime()
	{
		shutdown();
	}

	bool EngineRuntime::initialize(const Config& cfg, std::string* error)
	{
		auto fail = [&](const char* message) {
			if (error)
				*error = message;
			shutdown();
			return false;
		};

		if (m_initialized)
			return true;

		m_config = cfg;

		if (m_config.rootPath.empty())
			return fail("EngineRuntime: rootPath is empty");
		if (m_config.mediaPath.empty())
			return fail("EngineRuntime: mediaPath is empty");

		std::error_code ec;
		if (!std::filesystem::is_directory(m_config.mediaPath, ec))
			return fail("EngineRuntime: mediaPath does not exist");

		try
		{
           // Log::init() resolves a relative LordLog.cfg through Root. Create
			// Root before initializing the logger; otherwise Log::init() dereferences
			// Root::Instance() while it is still null in a headless server.
			m_root = LORD::Root::Instance();
			if (!m_root)
			{
				m_root = LordNew LORD::Root();
				m_ownsRoot = true;
			}

			if (!LORD::Log::isInitialized())
			{
				LORD::Log::init(m_config.forceLogAppend, m_config.clientMode,
					LORD::String(m_config.logConfigFile.string().c_str()));
				m_ownsLog = true;
			}
			// ArchiveManager is a Singleton; never double-create it.
			m_archiveManager = LORD::ArchiveManager::Instance();
			if (!m_archiveManager)
			{
				m_archiveManager = LordNew LORD::ArchiveManager();
				m_ownsArchiveManager = true;
			}

			m_fileSystemFactory = LordNew LORD::FileSystemArchiveFactory();
			m_archiveManager->addArchiveFactory(m_fileSystemFactory);

			m_resourceGroupManager = LORD::ResourceGroupManager::Instance();
			if (!m_resourceGroupManager)
			{
				m_resourceGroupManager = LordNew LORD::ResourceGroupManager();
				m_ownsResourceManager = true;
			}

			// The 2020 logic opens resources by the names that appear in
			// resource.cfg, e.g. "Media/Scripts/ScriptSetting.csv". The archive
			// location is therefore the directory *containing* Media, which is
			// exactly RootCfg::rootPath.
			m_resourceGroupManager->addResourceLocation(
				LORD::String(m_config.rootPath.string().c_str()), "FileSystem");

			m_initialized = true;
			return true;
		}
		catch (const LORD::Exception& e)
		{
			if (error)
				*error = toStd(e.getMessage());
			shutdown();
			return false;
		}
		catch (const std::exception& e)
		{
			if (error)
				*error = e.what();
			shutdown();
			return false;
		}
		catch (...)
		{
			return fail("EngineRuntime: unknown exception during initialization");
		}
	}

	void EngineRuntime::shutdown()
	{
		// Reverse order: resource groups -> archives -> factory -> log.
		if (m_resourceGroupManager && m_ownsResourceManager)
		{
			LordDelete m_resourceGroupManager;
			m_resourceGroupManager = nullptr;
			m_ownsResourceManager = false;
		}

		// ArchiveManager's destructor unloads archives through the factories,
		// so it must run before the factory is destroyed.
		if (m_archiveManager && m_ownsArchiveManager)
		{
			LordDelete m_archiveManager;
			m_archiveManager = nullptr;
			m_ownsArchiveManager = false;
		}

		if (m_fileSystemFactory)
		{
			LordDelete m_fileSystemFactory;
			m_fileSystemFactory = nullptr;
		}

		if (m_root && m_ownsRoot)
		{
			LordDelete m_root;
			m_root = nullptr;
			m_ownsRoot = false;
		}

		if (m_ownsLog && LORD::Log::isInitialized())
		{
			LORD::Log::uninit();
			m_ownsLog = false;
		}

		m_initialized = false;
	}

	namespace
	{
		// The 2020 code addresses files as "Media/Scripts/..." while the engine's
		// FileSystem archive index is flat (one level). Resolve through the index
		// first, then through the documented root-relative path.
		bool existsOnDisk(const std::filesystem::path& root, const std::string& name)
		{
			std::error_code ec;
			return std::filesystem::is_regular_file(
				resolveResourcePath(root, name), ec);
		}
	}

	bool EngineRuntime::resourceExists(const std::string& resourceName) const
	{
		if (!m_initialized)
			return false;
		if (m_resourceGroupManager && m_resourceGroupManager->resourceExists(
			LORD::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME,
			LORD::String(resourceName.c_str())))
			return true;
		return existsOnDisk(m_config.rootPath, resourceName);
	}

	bool EngineRuntime::readResource(const std::string& resourceName, std::string& out, std::string* error) const
	{
		out.clear();
		if (!m_initialized || !m_resourceGroupManager)
		{
			if (error)
				*error = "EngineRuntime is not initialized";
			return false;
		}

		LORD::DataStream* stream = nullptr;
		try
		{
			stream = m_resourceGroupManager->openResource(LORD::String(resourceName.c_str()));
		}
		catch (...)
		{
			stream = nullptr;
		}

		if (!stream)
		{
			// Fallback: direct root-relative access, matching the legacy
			// cwd-relative loading used by ScriptSetting/BlockLoader.
			std::ifstream file(resolveResourcePath(m_config.rootPath, resourceName),
				std::ios::binary);
			if (!file)
			{
				if (error)
					*error = "resource not found: " + resourceName;
				return false;
			}
			out.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
			return true;
		}

		const size_t size = stream->size();
		out.resize(size);
		if (size > 0)
			stream->read(&out[0], size);
		LordDelete stream;
		return true;
	}

	std::vector<std::string> EngineRuntime::listResources(const std::string& group) const
	{
		std::vector<std::string> result;
		if (!m_initialized || !m_resourceGroupManager)
			return result;

		const LORD::String groupName = group.empty()
			? LORD::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME
			: LORD::String(group.c_str());

		LORD::FileInfoList* info = m_resourceGroupManager->listResourceFileInfo(groupName);
		if (!info)
			return result;
		for (const auto& file : *info)
			result.emplace_back(file.filename.c_str());
		m_resourceGroupManager->releaseResourceFileInfo(info);
		return result;
	}

	void EngineRuntime::applyRootConfig(bool clientMode) const
	{
		LORD::Root::RootCfg cfg;
		cfg.rootPath = LORD::String(m_config.rootPath.string().c_str());
		cfg.resCfgFile = cfg.rootPath + "resource.cfg";
		cfg.bClientMode = clientMode;
		cfg.bEditorMode = false;
		cfg.bFixedAspect = false;
		cfg.bForceLogAppend = m_config.forceLogAppend;
		cfg.fAspectRadio = 9.0f / 16.0f;

		if (!LORD::Root::Instance())
			LordNew LORD::Root();

		LORD::Root::Instance()->initialize(cfg);
	}
}
