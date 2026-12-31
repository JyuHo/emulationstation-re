#pragma once

// What WebImageComponent did before its cache logic was written in Rust, for the parity test.

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <string>

namespace OldWebImage
{
	struct Files
	{
		virtual ~Files() = default;
		virtual bool exists(const std::string& path) const = 0;
		virtual int64_t changed(const std::string& path) const = 0;
		virtual void remove(const std::string& path) = 0;
	};

	struct Url
	{
		std::string protocol, host, path, query;

		static Url parse(const std::string& url)
		{
			Url ret;
			const std::string end("://");
			auto prot = std::search(url.begin(), url.end(), end.begin(), end.end());
			ret.protocol.assign(url.begin(), prot);
			for (char& c : ret.protocol)
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			if (prot == url.end())
				return ret;

			prot += end.length();
			auto pathStart = std::find(prot, url.end(), '/');
			ret.host.assign(prot, pathStart);
			for (char& c : ret.host)
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			auto queryStart = std::find(pathStart, url.end(), '?');
			ret.path.assign(pathStart, queryStart);
			if (queryStart != url.end())
				++queryStart;
			ret.query.assign(queryStart, url.end());
			return ret;
		}
	};

	enum class Choice
	{
		NotRemote,
		Ignore,
		Local,
		Queued
	};

	inline std::string hex(unsigned int value)
	{
		char text[16];
		snprintf(text, sizeof(text), "%08X", value);
		return text;
	}

	inline std::string cacheName(const std::string& address, const std::string& cacheRoot)
	{
		Url uri = Url::parse(address);
		if (uri.host.empty() || uri.path.empty())
			return "";

		if (!uri.path.empty() && uri.path[0] == '/')
			uri.path = uri.path.substr(1);
		std::string queryCrc;
		if (!uri.query.empty())
			queryCrc = "-" + hex(es_crc32(0, Utils::RustText::view(uri.query)));
		return cacheRoot + "/tmp/" + uri.host + "/" + uri.path + queryCrc;
	}

	inline std::string generic(const std::string& path)
	{
		std::string out;
		es_path_generic(Utils::RustText::view(path), &out, Utils::RustText::append);
		return out;
	}

	inline std::string parent(const std::string& path)
	{
		const EsText part = es_path_parent(Utils::RustText::view(path));
		return std::string(reinterpret_cast<const char*>(part.data), part.length);
	}

	struct WebImage
	{
		explicit WebImage(double keepInCacheDuration) : keep(keepInCacheDuration) {}

		double keep;
		bool waitLoaded = false;
		std::string urlToLoad;
		std::string localFile;

		bool hasPending() const
		{
			return !urlToLoad.empty() && !localFile.empty();
		}

		std::string takeUrl()
		{
			const std::string url = urlToLoad;
			urlToLoad.clear();
			return url;
		}

		Choice setImage(const std::string& path, const std::string& cacheRoot, int64_t now, Files& files)
		{
			waitLoaded = true;
			if (path.rfind("http://", 0) != 0 && path.rfind("https://", 0) != 0)
			{
				urlToLoad.clear();
				return Choice::NotRemote;
			}

			const std::string local = cacheName(path, cacheRoot);
			if (local.empty())
				return Choice::Ignore;

			if (files.exists(local))
			{
				bool keepLocal = true;
				if (keep == 0.0)
				{
					keepLocal = false;
					files.remove(local);
				}
				else if (keep > 0.0)
				{
					const int64_t changed = files.changed(local);
					const double duration = static_cast<double>(now) - static_cast<double>(changed);
					if (duration > keep)
					{
						keepLocal = false;
						files.remove(local);
					}
				}
				if (keepLocal)
				{
					localFile = local;
					urlToLoad.clear();
					return Choice::Local;
				}
			}

			urlToLoad = path;
			localFile = local;
			return Choice::Queued;
		}

		bool requestReady(bool success, const Files& files) const
		{
			return success && files.exists(localFile);
		}

		void cleanup(const std::string& cacheRoot, Files& files) const
		{
			if (keep != 0.0 || !files.exists(localFile))
				return;

			files.remove(localFile);
			const std::string root = generic(cacheRoot + "/tmp");
			std::string file = parent(generic(localFile));
			while (!file.empty() && file != root && file != localFile)
			{
				files.remove(file);
				file = parent(file);
			}
		}
	};
}   // namespace OldWebImage
