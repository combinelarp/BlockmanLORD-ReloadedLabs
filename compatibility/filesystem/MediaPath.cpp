#include "MediaPath.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <system_error>

#if defined(_WIN32)
#  include <windows.h>
#else
#  include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace blord::compat
{
	namespace
	{
		bool equalsNoCase(const std::string& a, const std::string& b)
		{
			if (a.size() != b.size())
				return false;
			for (size_t i = 0; i < a.size(); ++i)
			{
				if (std::tolower(static_cast<unsigned char>(a[i])) !=
					std::tolower(static_cast<unsigned char>(b[i])))
					return false;
			}
			return true;
		}

		// Find an entry named "Media" inside dir, tolerating capitalisation.
		std::optional<fs::path> findMediaChild(const fs::path& dir)
		{
			std::error_code ec;
			if (!fs::is_directory(dir, ec))
				return std::nullopt;

			// Fast path: exact names first.
			for (const char* name : { "Media", "media", "MEDIA" })
			{
				fs::path candidate = dir / name;
				if (fs::is_directory(candidate, ec))
					return candidate;
			}

#if defined(_WIN32)
			// Windows is case-insensitive; exact checks are enough.
			return std::nullopt;
#else
			for (const auto& entry : fs::directory_iterator(dir, fs::directory_options::skip_permission_denied, ec))
			{
				if (ec)
					break;
				if (entry.is_directory(ec) && equalsNoCase(entry.path().filename().string(), "Media"))
					return entry.path();
			}
			return std::nullopt;
#endif
		}

		std::optional<MediaLocation> makeLocation(const fs::path& root, const fs::path& media, const char* source)
		{
			MediaLocation loc;
			loc.rootPath = fs::absolute(root).lexically_normal();
			loc.mediaPath = fs::absolute(media).lexically_normal();
			loc.source = source;
			return loc;
		}
	}

	fs::path executablePath()
	{
#if defined(_WIN32)
		wchar_t buffer[MAX_PATH * 4] = { 0 };
		DWORD len = ::GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(std::size(buffer)));
		if (len == 0 || len >= std::size(buffer))
			return {};
		return fs::path(buffer);
#else
		char buffer[4096] = { 0 };
		ssize_t len = ::readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
		if (len <= 0)
			return {};
		return fs::path(std::string(buffer, static_cast<size_t>(len)));
#endif
	}

	std::optional<MediaLocation> locateMedia(const char* argv0)
	{
		std::error_code ec;

		// 1. Explicit override. Accept either the Media directory itself or
		//    the directory that contains it.
		if (const char* env = std::getenv("BLORD_MEDIA_ROOT"); env && *env)
		{
			fs::path p(env);
			if (fs::is_directory(p, ec) && equalsNoCase(p.filename().string(), "Media"))
				return makeLocation(p.parent_path(), p, "BLORD_MEDIA_ROOT");
			if (auto media = findMediaChild(p))
				return makeLocation(p, *media, "BLORD_MEDIA_ROOT");
		}

		// 2. Directory of argv[0].
		if (argv0 && *argv0)
		{
			fs::path p(argv0);
			if (p.has_parent_path())
			{
				if (auto media = findMediaChild(p.parent_path()))
					return makeLocation(p.parent_path(), *media, "argv[0]");
			}
		}

		// 3. Directory of the running executable.
		if (fs::path exe = executablePath(); !exe.empty())
		{
			if (auto media = findMediaChild(exe.parent_path()))
				return makeLocation(exe.parent_path(), *media, "executable");
		}

		// 4. Current working directory (2020 server convention).
		fs::path cwd = fs::current_path(ec);
		if (!ec)
		{
			if (auto media = findMediaChild(cwd))
				return makeLocation(cwd, *media, "cwd");

			// 5. Parent of cwd.
			if (auto media = findMediaChild(cwd.parent_path()))
				return makeLocation(cwd.parent_path(), *media, "cwd parent");

			// 6. Legacy build-tree layout (Bin/Debug, build/Release, ...).
			if (auto media = findMediaChild(cwd.parent_path().parent_path()))
				return makeLocation(cwd.parent_path().parent_path(), *media, "cwd grandparent");
		}

		return std::nullopt;
	}

	std::string normalizeResourcePath(const std::string& path)
	{
		std::string out;
		out.reserve(path.size());
		for (char c : path)
		{
			if (c == '\\')
				c = '/';
			if (c == '/' && !out.empty() && out.back() == '/')
				continue;
			out.push_back(c);
		}
		if (!out.empty() && out.front() == '/')
			out.erase(out.begin());
		return out;
	}

	fs::path resolveResourcePath(const fs::path& root, const std::string& resourceName)
	{
		return (root / normalizeResourcePath(resourceName)).lexically_normal();
	}
}
