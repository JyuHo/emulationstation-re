#include "versus/VersusJoinHost.h"

#include "utils/RustText.h"
#include "versus/Versus.h"
#include "versus/VersusFiles.h"
#include "versus/VersusGames.h"

namespace
{
	void advice(void* out, void* textOut, EsAppend append) noexcept
	{
		const auto& context = *static_cast<VersusJoinHostContext*>(out);
		const std::string text = context.files->advice();
		append(textOut, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	bool readPrints(void* out, EsVersusPrints* prints) noexcept
	{
		const auto& context = *static_cast<VersusJoinHostContext*>(out);
		return VersusGames::readPrints(context.versus, context.game, *prints);
	}
}   // namespace

EsVersusJoinHost versusJoinHost(VersusJoinHostContext& context)
{
	return { &context, advice, readPrints };
}
