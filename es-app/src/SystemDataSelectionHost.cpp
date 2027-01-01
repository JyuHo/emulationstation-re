// The host that gives the systems and their groups to the selection rules of Rust.
#include "SystemData.h"
#include "es_rust_system_selection.h"
#include "utils/RustText.h"

namespace SystemDataSelection
{
	bool boolSetting(void*, EsText key) noexcept;
	bool isUIModeFull(void*) noexcept;
	bool loadEmptySystems(void*) noexcept;
	int32_t totalGames(void*, void* system) noexcept;
	bool hasTheme(void*, void* system) noexcept;
	size_t random(void*, size_t count) noexcept;
}   // namespace SystemDataSelection

namespace
{
	void appendText(const std::string& text, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	SystemData* asSystem(void* system)
	{
		return static_cast<SystemData*>(system);
	}
}   // namespace

const EsSystemSelectionHost& systemSelectionHost()
{
	static const EsSystemSelectionHost host = {
		nullptr,
		[](void*, void* system) noexcept
		{ return asSystem(system) != nullptr && asSystem(system)->isCollection(); },
		[](void*, void* system) noexcept
		{ return asSystem(system) != nullptr && asSystem(system)->isGroupSystem(); },
		[](void*, void* system) noexcept
		{ return asSystem(system) != nullptr && asSystem(system)->isGameSystem(); },
		[](void*, void* system) noexcept
		{ return asSystem(system) != nullptr && asSystem(system)->isHidden(); },
		[](void*, void* system, void* out, EsAppend append) noexcept
		{
		    if (SystemData* data = asSystem(system))
			    appendText(data->getName(), out, append);
		},
		[](void*, void* system, void* out, EsAppend append) noexcept
		{
		    SystemData* data = asSystem(system);
		    const SystemEnvironmentData* environment = data != nullptr ? data->getSystemEnvData() : nullptr;
		    if (environment == nullptr)
			    return false;

		    appendText(environment->mGroup, out, append);
		    return true;
		},
		[](void*, void* system) noexcept
		{
		    SystemData* data = asSystem(system);
		    const SystemEnvironmentData* environment = data != nullptr ? data->getSystemEnvData() : nullptr;
		    return environment != nullptr && environment->mAutoUngroup;
		},
		SystemDataSelection::boolSetting,
		SystemDataSelection::isUIModeFull,
		SystemDataSelection::loadEmptySystems,
		SystemDataSelection::totalGames,
		SystemDataSelection::hasTheme,
		[](void*) noexcept
		{ return SystemData::sSystemVector.size(); },
		[](void*, size_t place) noexcept -> void*
		{ return place < SystemData::sSystemVector.size() ? static_cast<void*>(SystemData::sSystemVector[place]) : nullptr; },
		SystemDataSelection::random,
	};
	return host;
}
