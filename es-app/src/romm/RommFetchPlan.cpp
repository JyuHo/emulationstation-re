// The medias fetched with a rom. They are chosen in Rust: rust/es-utils/src/romm_download.rs
#include "romm/RommFetchPlan.h"

#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

namespace Romm
{
	using Utils::RustText::text;
	using Utils::RustText::views;

	namespace
	{
		void addMedia(void* out, const EsRommFetchMedia* item)
		{
			static_cast<std::vector<FetchMedia>*>(out)->push_back({ item->media, text(item->directory), text(item->file), text(item->path), item->removeFirst });
		}
	}   // namespace

	std::vector<FetchMedia> fetchPlan(const std::vector<std::string>& directories, const std::vector<std::string>& files,
	    const std::vector<std::string>& urls, const std::vector<uint8_t>& wanted, bool fresh, bool (*exists)(EsText path))
	{
		const std::vector<EsText> dirViews = views(directories);
		const std::vector<EsText> fileViews = views(files);
		const std::vector<EsText> urlViews = views(urls);

		std::vector<FetchMedia> plan;
		es_romm_download_fetch_plan({ dirViews.data(), dirViews.size() }, { fileViews.data(), fileViews.size() },
		    { urlViews.data(), urlViews.size() }, wanted.data(), fresh, exists, &plan, addMedia);
		return plan;
	}
}   // namespace Romm
