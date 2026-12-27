#pragma once
#ifndef ES_CORE_UTILS_URI_H
#define ES_CORE_UTILS_URI_H

#include "es_rust.h"
#include "utils/RustText.h"

#include <string>
#include <utility>

namespace Utils
{
	// The arguments of a web address, "https://site/path?key=value&other=value", in Rust (rust/es-utils/src/uri.rs)
	class Uri
	{
	  public:
		explicit Uri(std::string url)
		    : mUrl(std::move(url))
		{
		}

		// Empty if there is no such argument
		std::string argument(const std::string& key) const
		{
			std::string value;
			es_uri_argument(RustText::view(mUrl), RustText::view(key), &value, RustText::append);
			return value;
		}

		// The new argument is the last one. Those without a '=' are lost
		void setArgument(const std::string& key, const std::string& value)
		{
			std::string url;
			es_uri_set_argument(RustText::view(mUrl), RustText::view(key), RustText::view(value), &url, RustText::append);
			mUrl = std::move(url);
		}

		const std::string& toString() const
		{
			return mUrl;
		}

	  private:
		std::string mUrl;
	};
}   // namespace Utils

#endif   // ES_CORE_UTILS_URI_H
