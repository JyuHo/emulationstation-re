// Replacement of the files that must not be lost: the old one stays whole until the new one is complete,
// even if the disk is full.
#include "utils/FileSystemUtil.h"
#include "utils/FileSystemCache.h"

#include <cerrno>
#include <climits>
#include <cstdlib>
#include <fcntl.h>
#include <optional>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>

namespace Utils
{
	namespace FileSystem
	{
		static bool writeAll(int file, std::string_view text)
		{
			while (!text.empty())
			{
				const ssize_t written = ::write(file, text.data(), text.size());
				if (written < 0 && errno == EINTR)
					continue;
				if (written <= 0)
					return false;

				text.remove_prefix(static_cast<size_t>(written));
			}
			return true;
		}

		static bool writeNew(const std::string& path, std::string_view text, FileKind kind, const std::optional<struct stat>& old)
		{
			const bool isPrivate = kind == FileKind::Private;
			const int file = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, isPrivate ? 0600 : 0666);   // NOLINT
			if (file < 0)
				return false;

			if (old && !isPrivate)
			{
				// Some disks have neither owners nor rights
				(void)!fchown(file, old->st_uid, old->st_gid);
				(void)!fchmod(file, old->st_mode & 0777U);
			}

			const bool written = writeAll(file, text) && (kind == FileKind::Temporary || fsync(file) == 0);
			return ::close(file) == 0 && written;
		}

		// For a file that cannot be replaced: it is mounted alone, or nothing can be added to its folder
		static bool writeOver(const std::string& path, std::string_view text)
		{
			const int file = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);   // NOLINT
			if (file < 0)
				return false;

			const bool written = writeAll(file, text);
			return ::close(file) == 0 && written;
		}

		static std::string followLinks(const std::string& path)
		{
			char* real = realpath(path.c_str(), nullptr);
			if (real == nullptr)
				return path;

			std::string target = real;
			free(real);   // NOLINT
			return target;
		}

		bool replaceFile(const std::string& path, const std::string& text, FileKind kind)
		{
			const std::string target = followLinks(path);   // a link stays a link
			const std::string part = target + ".tmp";

			std::optional<struct stat> old;
			struct stat info{};
			if (stat(target.c_str(), &info) == 0)
				old = info;

			::unlink(part.c_str());   // left by an interrupted writing, with other rights perhaps
			errno = 0;
			bool replaced = false;
			if (writeNew(part, text, kind, old))
				replaced = std::rename(part.c_str(), target.c_str()) == 0 || writeOver(target, text);
			else if ((errno == EACCES || errno == EPERM) && old)
				replaced = writeOver(target, text);

			::unlink(part.c_str());
			FileCache::remove(getGenericPath(path));
			FileCache::remove(getGenericPath(target));
			return replaced;
		}

		bool keepDamagedFile(const std::string& path)
		{
			struct stat info{};
			if (stat(path.c_str(), &info) == 0 && info.st_size == 0)
				return true;   // nothing to lose

			const std::string copy = path + ".damaged";
			const std::string part = copy + ".tmp";
			if (exists(path, false) && copyFile(path, part) && std::rename(part.c_str(), copy.c_str()) == 0)
				return true;

			::unlink(part.c_str());
			return false;
		}
	}   // namespace FileSystem
}   // namespace Utils
