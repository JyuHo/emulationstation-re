#include "romm/RommUrl.h"

#include "utils/StringUtil.h"

namespace Romm
{
	std::string normalizeUrl(const std::string& url)
	{
		std::string ret = Utils::String::trim(url);
		if (ret.empty())
			return ret;

		// Default to HTTPS. A plain HTTP server is still supported when the user
		// types the scheme explicitly.
		if (ret.find("://") == std::string::npos)
			ret = "https://" + ret;

		while (!ret.empty() && ret.back() == '/')
			ret.pop_back();

		return ret;
	}
}   // namespace Romm
