// Compares the web image cache logic, now in Rust, with the C++ WebImageComponent it replaced
// (reference/OldWebImage.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldWebImage.h"

#include "es_rust_web_image.h"
#include "utils/RustText.h"

#include <cstdio>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 12)
			printf("FAILED %s\n", what.c_str());
	}

	struct FakeFiles : OldWebImage::Files
	{
		std::map<std::string, int64_t> files;
		std::vector<std::string> removed;

		bool exists(const std::string& path) const override
		{
			return files.count(path) != 0;
		}

		int64_t changed(const std::string& path) const override
		{
			auto it = files.find(path);
			return it == files.end() ? 0 : it->second;
		}

		void remove(const std::string& path) override
		{
			removed.push_back(path);
			files.erase(path);
		}

		void add(const std::string& path, int64_t date)
		{
			files[path] = date;
		}
	};

	extern "C" bool ffiExists(void* context, EsText path)
	{
		return static_cast<FakeFiles*>(context)->exists(Utils::RustText::text(path));
	}

	extern "C" int64_t ffiChanged(void* context, EsText path)
	{
		return static_cast<FakeFiles*>(context)->changed(Utils::RustText::text(path));
	}

	extern "C" void ffiRemove(void* context, EsText path)
	{
		static_cast<FakeFiles*>(context)->remove(Utils::RustText::text(path));
	}

	EsWebImageFiles callbacks(FakeFiles& files)
	{
		return { &files, ffiExists, ffiChanged, ffiRemove };
	}

	const char* const ADDRESSES[] = {
		"http://Host.Com/a/B.png",
		"https://example.org/path/to/picture.jpg?token=XyZ&sig=42",
		"http://host/",
		"http://host",
		"http:///path",
		"HTTP://HOST/path",
		"ftp://host/path",
		"/local/file.png",
		"",
		"http://host/a/b/c.bin?x=1",
		"http://host/path?x",
		"https://site.example/é.png?q=é",
		"http://user:pass@host/path?query=?more",
		"http://host/dir//double//slash.png",
	};

	std::string address()
	{
		return ADDRESSES[below(static_cast<int>(std::size(ADDRESSES)))];
	}

	std::string cacheRoot()
	{
		static const char* const ROOTS[] = { "/cache", "/cache/", "/home/user/.cache/es", "/a/b/c" };
		return ROOTS[below(static_cast<int>(std::size(ROOTS)))];
	}

	double keepDuration()
	{
		static const double VALUES[] = { 0.0, -1.0, -20.0, 0.5, 1.0, 10.0, 3600.0, 86400.0 };
		return VALUES[below(static_cast<int>(std::size(VALUES)))];
	}

	void oneCase()
	{
		const double keep = keepDuration();
		OldWebImage::WebImage old(keep);
		EsWebImage* const now = es_web_image_new(keep);
		FakeFiles oldFiles;
		FakeFiles newFiles;

		const std::string root = cacheRoot();
		int64_t nowTime = 1'700'000'000 + below(1'000'000);

		auto addBoth = [&](const std::string& path, int64_t date)
		{
			oldFiles.add(path, date);
			newFiles.add(path, date);
		};

		auto compareState = [&]()
		{
			check(old.waitLoaded == es_web_image_wait_loaded(now), "wait loaded");
			check(old.hasPending() == es_web_image_has_pending(now), "has pending");
			std::string local;
			es_web_image_local_file(now, &local, Utils::RustText::append);
			check(old.localFile == local, "local file");
			std::string url;
			es_web_image_url_to_load(now, &url, Utils::RustText::append);
			check(old.urlToLoad == url, "url to load");
			check(oldFiles.files == newFiles.files && oldFiles.removed == newFiles.removed, "files changed");
		};

		for (int step = 0, steps = 1 + below(10); step < steps; ++step)
		{
			switch (below(9))
			{
			case 0:
			case 1:
			{
				const std::string path = address();
				const std::string candidate = OldWebImage::cacheName(path, root);
				if (!candidate.empty() && below(3) != 0)
					addBoth(candidate, nowTime - static_cast<int64_t>(below(100000)));
				const OldWebImage::Choice oldChoice = old.setImage(path, root, nowTime, oldFiles);
				const EsWebImageFiles newCallbacks = callbacks(newFiles);
				const EsWebImageChoice newChoice = es_web_image_set_image(now, Utils::RustText::view(path), Utils::RustText::view(root), nowTime, &newCallbacks);
				const int mismatch = (oldChoice == OldWebImage::Choice::NotRemote) != (newChoice == ES_WEB_IMAGE_NOT_REMOTE)
				    || (oldChoice == OldWebImage::Choice::Ignore) != (newChoice == ES_WEB_IMAGE_IGNORE)
				    || (oldChoice == OldWebImage::Choice::Local) != (newChoice == ES_WEB_IMAGE_LOCAL)
				    || (oldChoice == OldWebImage::Choice::Queued) != (newChoice == ES_WEB_IMAGE_QUEUED);
				check(!mismatch, "choice");
				std::string actualLocal;
				es_web_image_local_file(now, &actualLocal, Utils::RustText::append);
				check(old.localFile == actualLocal, "local file after set");
				check(old.hasPending() == es_web_image_has_pending(now), "pending after set");
				break;
			}
			case 2:
			{
				const bool oldPending = old.hasPending();
				const bool newPending = es_web_image_has_pending(now);
				check(oldPending == newPending, "pending before take");
				if (oldPending && newPending)
				{
					const std::string oldUrl = old.takeUrl();
					std::string newUrl;
					es_web_image_take_url_to_load(now, &newUrl, Utils::RustText::append);
					check(oldUrl == newUrl, "url taken");
				}
				break;
			}
			case 3:
			{
				const bool success = yes();
				if (below(3) != 0)
				{
					const std::string local = old.localFile;
					if (!local.empty())
						addBoth(local, nowTime);
				}
				const EsWebImageFiles newCallbacks = callbacks(newFiles);
				check(old.requestReady(success, oldFiles) == es_web_image_request_ready(now, success, &newCallbacks), "request ready");
				break;
			}
			case 4:
			{
				const bool wait = yes();
				old.waitLoaded = wait;
				es_web_image_set_wait_loaded(now, wait);
				break;
			}
			case 5:
			{
				old.cleanup(root, oldFiles);
				const EsWebImageFiles newCallbacks = callbacks(newFiles);
				es_web_image_cleanup(now, Utils::RustText::view(root), &newCallbacks);
				break;
			}
			case 6:
			{
				nowTime += static_cast<int64_t>(below(200000)) - 1000;
				break;
			}
			case 7:
			{
				// A local address and a remote one in a row, to check the remembered pending fields
				for (int i = 0; i < 2; ++i)
				{
					const std::string path = i == 0 ? address() : (yes() ? "/local" : "http://host/path");
					const std::string candidate = OldWebImage::cacheName(path, root);
					if (!candidate.empty() && yes())
						addBoth(candidate, nowTime - below(100000));
					const OldWebImage::Choice oldChoice = old.setImage(path, root, nowTime, oldFiles);
					const EsWebImageFiles newCallbacks = callbacks(newFiles);
					const EsWebImageChoice newChoice = es_web_image_set_image(now, Utils::RustText::view(path), Utils::RustText::view(root), nowTime, &newCallbacks);
					check((oldChoice == OldWebImage::Choice::Local) == (newChoice == ES_WEB_IMAGE_LOCAL)
					          && (oldChoice == OldWebImage::Choice::Queued) == (newChoice == ES_WEB_IMAGE_QUEUED)
					          && (oldChoice == OldWebImage::Choice::Ignore) == (newChoice == ES_WEB_IMAGE_IGNORE)
					          && (oldChoice == OldWebImage::Choice::NotRemote) == (newChoice == ES_WEB_IMAGE_NOT_REMOTE),
					    "choice twice");
				}
				break;
			}
			default:
			{
				// Cleanup after a transient picture when its file is kept in the cache
				if (keep == 0.0)
				{
					const std::string local = old.localFile;
					if (!local.empty())
						addBoth(local, nowTime);
				}
				break;
			}
			}
			compareState();
		}

		old.cleanup(root, oldFiles);
		const EsWebImageFiles finalCallbacks = callbacks(newFiles);
		es_web_image_cleanup(now, Utils::RustText::view(root), &finalCallbacks);
		compareState();
		es_web_image_free(now);
	}
}   // namespace

int main()
{
	for (int i = 0; i < 3000; ++i)
		oneCase();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
