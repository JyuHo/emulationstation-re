#include "ZipFile.h"

#include "RustText.h"
#include "StringUtil.h"
#include "es_rust.h"
#include "es_rust_core_helpers.h"
#include "md5.h"

#include <algorithm>
#include <ctime>
#include <utime.h>

// ZIP reader used by themes and media archives, over the one in Rust (rust/es-utils/src/zip.rs). Names are given
// in UTF-8, and found whatever their case. The archive stays open until another one is loaded or the object is
// destroyed. The content of an entry is given piece by piece, never the whole archive.
namespace Utils
{
	namespace Zip
	{
		unsigned int ZipFile::computeCRC(unsigned int crc, const void* ptr, size_t buf_len)
		{
			return es_crc32(crc, { static_cast<const uint8_t*>(ptr), buf_len });
		}

		bool ZipFile::gunzip(const std::string& data, std::string& output)
		{
			std::string content;
			if (!es_gunzip(RustText::view(data), &content, RustText::append))
				return false;

			output = std::move(content);
			return true;
		}

		ZipFile::~ZipFile()
		{
			es_zip_close(mZip);
		}

		bool ZipFile::load(const std::string& filename)
		{
			es_zip_close(mZip);
			mZip = es_zip_open(RustText::view(filename));
			return mZip != nullptr;
		}

		std::vector<ZipInfo> ZipFile::infolist()
		{
			std::vector<ZipInfo> ret;
			if (mZip == nullptr)
				return ret;

			es_zip_entries(mZip, &ret, [](void* out, const EsZipEntry* entry)
			    {
				ZipInfo info;
				info.filename.assign(reinterpret_cast<const char*>(entry->name.data), entry->name.length);
				info.compress_size = entry->compressedSize;
				info.file_size = entry->size;
				info.crc = entry->crc;
				static_cast<std::vector<ZipInfo>*>(out)->push_back(info); });
			return ret;
		}

		std::vector<std::string> ZipFile::namelist()
		{
			std::vector<std::string> ret;
			for (const auto& it : infolist())
				ret.push_back(it.filename);

			return ret;
		}

		// The time of an entry is a local one, with the date of DOS
		static void setFileTime(const std::string& path, const EsDosTime& time)
		{
			const EsDosTimeFields fields = es_core_dos_time_fields(time.date, time.time);
			struct tm tm{};
			tm.tm_isdst = -1;
			tm.tm_year = fields.year;
			tm.tm_mon = fields.month;
			tm.tm_mday = fields.day;
			tm.tm_hour = fields.hour;
			tm.tm_min = fields.minute;
			tm.tm_sec = fields.second;

			struct utimbuf times{};
			times.actime = times.modtime = mktime(&tm);
			utime(path.c_str(), &times);
		}

		bool ZipFile::staysInFolder(const std::string& member)
		{
			return es_path_stays_in_folder(RustText::view(member));
		}

		bool ZipFile::extract(const std::string& member, const std::string& path, bool pathIsFullPath)
		{
			if (mZip == nullptr || (!pathIsFullPath && !staysInFolder(member)))
				return false;

			const std::string fullPath = pathIsFullPath ? path : path + "/" + member;
			EsDosTime time{};
			if (!es_zip_extract(mZip, RustText::view(member), RustText::view(fullPath), &time))
				return false;

			setFileTime(fullPath, time);
			return true;
		}

		bool ZipFile::readBuffered(const std::string& name, zip_callback pCallback, void* pOpaque)
		{
			return mZip != nullptr && es_zip_read(mZip, RustText::view(name), pOpaque, pCallback);
		}

		std::string ZipFile::getFileCrc(const std::string& name)
		{
			for (const auto& it : infolist())
				if (it.filename == name)
					return Utils::String::toHexString(it.crc);

			return "";
		}

		static size_t updateMd5(void* md5, uint64_t /*place*/, const void* data, size_t length)
		{
			static_cast<MD5*>(md5)->update(static_cast<const char*>(data), length);
			return length;
		}

		std::string ZipFile::getFileMd5(const std::string& name)
		{
			MD5 md5;
			if (!readBuffered(name, updateMd5, &md5))
				return "";

			md5.finalize();
			return md5.hexdigest();
		}

		std::string ZipFile::getAllFilesMd5()
		{
			if (mZip == nullptr)
				return "";

			auto files = namelist();
			std::vector<EsText> views;
			views.reserve(files.size());
			for (const auto& file : files)
				views.push_back(RustText::view(file));
			std::vector<std::string> sorted;
			es_core_sort_texts({ views.data(), views.size() }, &sorted, RustText::addItem);

			MD5 md5;
			for (const auto& file : sorted)
				if (!readBuffered(file, updateMd5, &md5))
					return "";

			md5.finalize();
			return md5.hexdigest();
		}
	}   // namespace Zip
}   // namespace Utils
