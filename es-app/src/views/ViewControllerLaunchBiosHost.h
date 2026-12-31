#pragma once
#ifndef ES_APP_VIEWS_VIEW_CONTROLLER_LAUNCH_BIOS_HOST_H
#define ES_APP_VIEWS_VIEW_CONTROLLER_LAUNCH_BIOS_HOST_H

// What the missing BIOS check of a launch asks of ApiSystem for its Rust rule (ui_final_views.rs).

#include "ApiSystem.h"
#include "es_rust_ui_final_views.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

namespace ViewLaunchHosts
{
	inline const std::vector<BiosSystem>& biosSystems(void* context) noexcept
	{
		return *static_cast<const std::vector<BiosSystem>*>(context);
	}

	inline size_t biosCount(void* context) noexcept
	{
		return biosSystems(context).size();
	}

	inline void appendBiosText(const std::string& value, void* out, EsAppend append) noexcept
	{
		if (!value.empty())
			append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	inline void biosSystemName(void* context, size_t system, void* out, EsAppend append) noexcept
	{
		appendBiosText(biosSystems(context)[system].name, out, append);
	}

	inline size_t biosFileCount(void* context, size_t system) noexcept
	{
		return biosSystems(context)[system].bios.size();
	}

	inline void biosFileStatus(void* context, size_t system, size_t file, void* out, EsAppend append) noexcept
	{
		appendBiosText(biosSystems(context)[system].bios[file].status, out, append);
	}

	inline bool missingBios(std::vector<BiosSystem>& systems, const std::string& systemName)
	{
		const EsFinalBiosHost host = { &systems, biosCount, biosSystemName, biosFileCount, biosFileStatus };
		return es_final_missing_bios(&host, Utils::RustText::view(systemName));
	}
}   // namespace ViewLaunchHosts

#endif   // ES_APP_VIEWS_VIEW_CONTROLLER_LAUNCH_BIOS_HOST_H
