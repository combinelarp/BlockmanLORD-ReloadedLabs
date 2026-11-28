/********************************************************************
filename:  MediaPath.hpp
purpose:   Locates the game's ./Media/ resource directory for both the
           2020 server (cwd-relative) and the 2023 client (exe-relative)
           startup conventions, without hardcoding machine paths.
*********************************************************************/
#ifndef BLORD_COMPAT_MEDIA_PATH_HPP
#define BLORD_COMPAT_MEDIA_PATH_HPP

#include <filesystem>
#include <optional>
#include <string>

namespace blord::compat
{
	struct MediaLocation
	{
		// Directory that contains "./Media" (this is what becomes RootCfg::rootPath).
		std::filesystem::path rootPath;
		// The Media directory itself.
		std::filesystem::path mediaPath;
		// Human readable explanation of which rule matched (for logs/diagnostics).
		std::string source;
	};

	// Absolute path of the running executable, or empty on failure.
	std::filesystem::path executablePath();

	// Resolve the Media directory.
	// Search order (first existing wins):
	//   1. BLORD_MEDIA_ROOT env var (points at Media itself or at its parent)
	//   2. <dir of argv[0]>/Media
	//   3. <dir of executable>/Media
	//   4. <cwd>/Media
	//   5. <parent of cwd>/Media
	//   6. <cwd>/../../Media  (build-tree layout, e.g. build/Release/)
	// The lookup is case-insensitive for "Media" because the 2020 server and
	// 2023 client ship the folder under different capitalisation on Linux.
	std::optional<MediaLocation> locateMedia(const char* argv0 = nullptr);

	// Convert '\' to '/' and collapse duplicated separators so that legacy
	// resource names ("Media//Scripts\\x.csv") resolve through the engine.
	std::string normalizeResourcePath(const std::string& path);

	// Normalize and make absolute against the supplied root.
	std::filesystem::path resolveResourcePath(const std::filesystem::path& root,
		const std::string& resourceName);
}

#endif // BLORD_COMPAT_MEDIA_PATH_HPP
