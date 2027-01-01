// The global settings and the random choice of the selection rules of Rust.
#include "SystemData.h"
#include "Settings.h"
#include "es_rust_system_selection.h"
#include "utils/Randomizer.h"
#include "utils/RustText.h"
#include "views/UIModeController.h"

namespace SystemDataSelection
{
	bool boolSetting(void*, EsText key) noexcept
	{
		return Settings::getInstance()->getBool(Utils::RustText::text(key));
	}

	bool isUIModeFull(void*) noexcept
	{
		return UIModeController::getInstance()->isUIModeFull();
	}

	bool loadEmptySystems(void*) noexcept
	{
		return UIModeController::LoadEmptySystems();
	}

	int32_t totalGames(void*, void* system) noexcept
	{
		SystemData* data = static_cast<SystemData*>(system);
		GameCountInfo* info = data != nullptr ? data->getGameCountInfo() : nullptr;
		return info != nullptr ? info->totalGames : 0;
	}

	bool hasTheme(void*, void* system) noexcept
	{
		SystemData* data = static_cast<SystemData*>(system);
		return data != nullptr && data->getTheme() != nullptr;
	}

	size_t random(void*, size_t count) noexcept
	{
		return static_cast<size_t>(Randomizer::random(static_cast<int>(count)));
	}
}   // namespace SystemDataSelection
