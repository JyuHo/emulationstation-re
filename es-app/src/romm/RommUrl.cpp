#include "romm/RommUrl.h"

#include "es_rust.h"
#include "utils/RustText.h"

namespace Romm
{
	std::string normalizeUrl(const std::string& url)
	{
		std::string ret;
		es_romm_server(Utils::RustText::view(url), &ret, Utils::RustText::append);
		return ret;
	}
}   // namespace Romm
