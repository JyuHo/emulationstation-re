#include "romm/RommPlatforms.h"

#include "es_rust.h"
#include "utils/RustTexts.h"

namespace Romm
{
	std::string mapPlatformToSystem(const std::string& slug, const std::string& fsSlug,
	    const std::map<std::string, std::string>& platformsBinding, const std::set<std::string>& esSystems)
	{
		using namespace Utils::RustText;
		const std::vector<EsText> systems = views(esSystems);
		const auto binding = platformsBinding.find(fsSlug);
		const EsText platform = binding == platformsBinding.cend() ? EsText{} : view(binding->second);
		std::string system;
		es_romm_system(view(slug), view(fsSlug), platform, { systems.data(), systems.size() }, &system, append);
		return system;
	}
}   // namespace Romm
