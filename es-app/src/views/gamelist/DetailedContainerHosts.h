#pragma once
#ifndef ES_APP_VIEWS_GAME_LIST_DETAILED_CONTAINER_HOSTS_H
#define ES_APP_VIEWS_GAME_LIST_DETAILED_CONTAINER_HOSTS_H

// What the details of a game ask of its components, for game_details.rs.

#include "components/ImageComponent.h"
#include "components/VideoComponent.h"
#include "es_rust_ui_views.h"
#include "utils/RustText.h"

#include <string>

namespace DetailedContainerHosts
{
	inline EsLaunchMedia launchMedia(VideoComponent* video, ImageComponent* image, ImageComponent* thumbnail) noexcept
	{
		return es_game_launch_media(video != nullptr && video->isVisible(),
		    image != nullptr && image->isVisible() && image->hasImage(),
		    thumbnail != nullptr && thumbnail->isVisible() && thumbnail->hasImage());
	}

	inline std::string valueOrUnknown(const std::string& value, const std::string& unknown)
	{
		std::string text;
		es_game_value_or_unknown(Utils::RustText::view(value), Utils::RustText::view(unknown), &text, Utils::RustText::append);
		return text;
	}

	inline std::string favoriteText(bool favorite, const std::string& yes, const std::string& no)
	{
		std::string text;
		es_game_favorite_text(favorite, Utils::RustText::view(yes), Utils::RustText::view(no), &text, Utils::RustText::append);
		return text;
	}

	inline std::string playersText(const std::string& value, bool singleDigit, const std::string& unknown)
	{
		std::string text;
		es_game_players_text(Utils::RustText::view(value), singleDigit, Utils::RustText::view(unknown), &text, Utils::RustText::append);
		return text;
	}

	inline EsFolderPicturePlan folderPictures(bool hasVideo, bool videoShowsSnapshots, bool hasThumbs, bool isVideoView, bool hasThumbnail,
	    bool thumbnailHasImage) noexcept
	{
		const EsFolderPictureFlags flags = { hasVideo, videoShowsSnapshots, hasThumbs, isVideoView, hasThumbnail, thumbnailHasImage };
		return es_folder_picture_plan(&flags);
	}
}   // namespace DetailedContainerHosts

#endif   // ES_APP_VIEWS_GAME_LIST_DETAILED_CONTAINER_HOSTS_H
