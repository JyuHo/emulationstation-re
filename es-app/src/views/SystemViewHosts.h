#pragma once
#ifndef ES_APP_VIEWS_SYSTEM_VIEW_HOSTS_H
#define ES_APP_VIEWS_SYSTEM_VIEW_HOSTS_H

// What the information of a system asks of it, for system_navigation.rs.

#include "CollectionSystemManager.h"
#include "SystemData.h"
#include "es_rust_ui_views.h"

namespace SystemViewHosts
{
	struct InformationContext
	{
		SystemData* system;
	};

	inline bool infoIsGameSystem(void* context) noexcept
	{
		return static_cast<InformationContext*>(context)->system->isGameSystem();
	}

	inline bool infoIsGroupSystem(void* context) noexcept
	{
		return static_cast<InformationContext*>(context)->system->isGroupSystem();
	}

	inline int32_t infoGameCount(void* context) noexcept
	{
		return static_cast<InformationContext*>(context)->system->getGameCountInfo()->visibleGames;
	}

	inline bool infoIsBundle(void* context) noexcept
	{
		return static_cast<InformationContext*>(context)->system == CollectionSystemManager::get()->getCustomCollectionsBundle();
	}

	inline int32_t infoCollectionCount(void* context) noexcept
	{
		return static_cast<InformationContext*>(context)->system->getRootFolder()->getChildCount();
	}

	inline bool infoIsPlatformIgnore(void* context) noexcept
	{
		return static_cast<InformationContext*>(context)->system->hasPlatformId(PlatformIds::PLATFORM_IGNORE);
	}

	inline bool infoIsCollection(void* context) noexcept
	{
		return static_cast<InformationContext*>(context)->system->isCollection();
	}

	inline EsSystemsInfo information(SystemData* system, bool countOnly)
	{
		InformationContext context = { system };
		const EsSystemsInfoHost host = { &context, infoIsGameSystem, infoIsGroupSystem, infoGameCount, infoIsBundle, infoCollectionCount,
			infoIsPlatformIgnore, infoIsCollection };
		return es_systems_information(&host, countOnly);
	}
}   // namespace SystemViewHosts

#endif   // ES_APP_VIEWS_SYSTEM_VIEW_HOSTS_H
