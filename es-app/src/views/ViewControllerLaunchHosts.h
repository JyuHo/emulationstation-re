#pragma once
#ifndef ES_APP_VIEWS_VIEW_CONTROLLER_LAUNCH_HOSTS_H
#define ES_APP_VIEWS_VIEW_CONTROLLER_LAUNCH_HOSTS_H

// What the launch of a game asks to the rest of ES for its Rust rules (view_navigation.rs).

#include "ApiSystem.h"
#include "FileData.h"
#include "LaunchGameOptions.h"
#include "Settings.h"
#include "SystemConf.h"
#include "es_rust_ui_layout.h"
#include "es_rust_ui_views.h"
#include "guis/GuiImageViewer.h"
#include "romm/RommCatalog.h"
#include "romm/RommSaves.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

namespace ViewLaunchHosts
{
	struct ImageViewerContext
	{
		FileData* game;
	};

	inline bool viewerIsVideo(void* context) noexcept
	{
		return Utils::FileSystem::isVideo(static_cast<ImageViewerContext*>(context)->game->getPath());
	}

	inline bool viewerIsDocument(void* context) noexcept
	{
		return GuiImageViewer::isDocument(static_cast<ImageViewerContext*>(context)->game->getPath());
	}

	inline bool viewerIsAudio(void* context) noexcept
	{
		return Utils::FileSystem::isAudio(static_cast<ImageViewerContext*>(context)->game->getPath());
	}

	inline bool viewerImageExists(void* context) noexcept
	{
		return Utils::FileSystem::exists(static_cast<ImageViewerContext*>(context)->game->getImagePath());
	}

	inline EsViewerHost imageViewerHost(ImageViewerContext& context) noexcept
	{
		return { &context, viewerIsVideo, viewerIsDocument, viewerIsAudio, viewerImageExists };
	}

	struct LaunchOptionsContext
	{
		FileData* game;
		const LaunchGameOptions& options;
	};

	inline bool launchIsLocked(void* context) noexcept
	{
		return static_cast<LaunchOptionsContext*>(context)->options.isLocked();
	}

	inline bool launchNetplayEnabled(void*) noexcept
	{
		return SystemConf::getInstance()->getBool("global.netplay");
	}

	inline bool launchIsConnected(void*) noexcept
	{
		return es_network_connected(Utils::RustText::view(ApiSystem::getInstance()->getIpAddress()));
	}

	inline bool launchSupportsNetplay(void* context) noexcept
	{
		return static_cast<LaunchOptionsContext*>(context)->game->isNetplaySupported();
	}

	inline bool launchAutoCreateLobby(void*) noexcept
	{
		return Settings::getInstance()->getBool("NetPlayAutomaticallyCreateLobby");
	}

	inline EsNetplayHost netplayHost(LaunchOptionsContext& context) noexcept
	{
		return { &context, launchIsLocked, launchNetplayEnabled, launchIsConnected, launchSupportsNetplay, launchAutoCreateLobby };
	}

	inline bool launchHasSaveState(void* context) noexcept
	{
		return static_cast<LaunchOptionsContext*>(context)->options.saveStateInfo != nullptr;
	}

	inline bool launchRommSavesEnabled(void*) noexcept
	{
		return Romm::RommSaves::isEnabled();
	}

	inline int32_t launchRommId(void* context) noexcept
	{
		return Romm::RommCatalog::getRomId(static_cast<LaunchOptionsContext*>(context)->game->getPath());
	}

	inline bool launchRommConsumeChecked(void* context) noexcept
	{
		return Romm::RommSaves::consumeChecked(static_cast<LaunchOptionsContext*>(context)->game->getPath());
	}

	inline EsRommSavesHost rommSavesHost(LaunchOptionsContext& context) noexcept
	{
		return { &context, launchRommSavesEnabled, launchHasSaveState, launchIsLocked, launchRommId, launchRommConsumeChecked };
	}
}   // namespace ViewLaunchHosts

#endif   // ES_APP_VIEWS_VIEW_CONTROLLER_LAUNCH_HOSTS_H
