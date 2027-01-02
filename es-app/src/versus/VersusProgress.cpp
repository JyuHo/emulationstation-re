#include "versus/VersusProgress.h"

#include "es_rust_online_play.h"
#include "utils/RustText.h"

namespace
{
	bool isCancelled(void* context) noexcept
	{
		return static_cast<const VersusProgress*>(context)->isCancelled();
	}

	void tellPage(void* context, EsText text) noexcept
	{
		static_cast<const VersusProgress*>(context)->tell(Utils::RustText::text(text));
	}
}   // namespace

EsVersusProgress VersusProgress::forRust() const
{
	return { const_cast<VersusProgress*>(this), ::isCancelled, ::tellPage };   // it is only read
}
