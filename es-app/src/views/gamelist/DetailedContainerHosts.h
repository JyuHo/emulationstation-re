#pragma once
#ifndef ES_APP_VIEWS_GAME_LIST_DETAILED_CONTAINER_HOSTS_H
#define ES_APP_VIEWS_GAME_LIST_DETAILED_CONTAINER_HOSTS_H

// What the details of a game ask of its components, for game_details.rs.

#include "components/ImageComponent.h"
#include "components/VideoComponent.h"
#include "es_rust_ui_views.h"

namespace DetailedContainerHosts
{
	inline EsLaunchMedia launchMedia(VideoComponent* video, ImageComponent* image, ImageComponent* thumbnail) noexcept
	{
		return es_game_launch_media(video != nullptr && video->isVisible(),
		    image != nullptr && image->isVisible() && image->hasImage(),
		    thumbnail != nullptr && thumbnail->isVisible() && thumbnail->hasImage());
	}

	inline EsFolderPicturePlan folderPictures(bool hasVideo, bool videoShowsSnapshots, bool hasThumbs, bool isVideoView, bool hasThumbnail,
	    bool thumbnailHasImage) noexcept
	{
		const EsFolderPictureFlags flags = { hasVideo, videoShowsSnapshots, hasThumbs, isVideoView, hasThumbnail, thumbnailHasImage };
		return es_folder_picture_plan(&flags);
	}
}   // namespace DetailedContainerHosts

#endif   // ES_APP_VIEWS_GAME_LIST_DETAILED_CONTAINER_HOSTS_H
