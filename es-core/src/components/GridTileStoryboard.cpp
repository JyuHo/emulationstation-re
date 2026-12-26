// Grid tile visibility and storyboard handling.
// Activation storyboards drive the entrance animation; onShow/onHide start
// and stop the preview video according to the user's video settings.
#include "GridTileComponent.h"

#include "resources/TextureResource.h"
#include "ThemeData.h"

#include <algorithm>

#include "animations/LambdaAnimation.h"
#include "ImageIO.h"

#include "components/VideoVlcComponent.h"
#include "utils/FileSystemUtil.h"

#include "Settings.h"
#include "ImageGridComponent.h"

#define VIDEODELAY 100

void GridTileComponent::handleStoryBoard(bool activate)
{
	if (hasStoryBoard() && (isStoryBoardRunning("activate") || isStoryBoardRunning("deactivate")))
		deselectStoryboard(false);

	if (selectStoryboard(activate ? "activate" : "deactivate"))
		startStoryboard();
	else if (selectStoryboard())
		startStoryboard();

	for (auto comp : enumerateExtraChildrens())
	{
		if (comp->isStoryBoardRunning("activate") || comp->isStoryBoardRunning("deactivate"))
			comp->deselectStoryboard(false);

		if (comp->selectStoryboard(activate ? "activate" : "deactivate"))
		{
			comp->startStoryboard();
			comp->update(0);
		}
		else if (comp->selectStoryboard())
		{
			if (!comp->isStoryBoardRunning())
			{
				comp->startStoryboard();
				comp->update(0);
			}
		}
		else if (!activate)
		{
			if (comp->isStoryBoardRunning("scroll"))
				comp->deselectStoryboard(false);

			if (comp->selectStoryboard("scroll"))
			{
				comp->startStoryboard();
				comp->update(0);
			}
		}
	}
}

void GridTileComponent::onShow()
{
	GuiComponent::onShow();

	if (isSelected())
		handleStoryBoard(true);
	else
	{
		if (selectStoryboard())
			startStoryboard();

		for (auto comp : enumerateExtraChildrens())
		{
			if (comp->selectStoryboard())
				comp->startStoryboard();
			else if (comp->selectStoryboard("scroll"))
				comp->startStoryboard();
		}
	}

	resize();
}

void GridTileComponent::onHide()
{
	GuiComponent::onHide();

	if (isSelected())
	{
		if (hasStoryBoard() && isStoryBoardRunning())
			deselectStoryboard(true);

		for (auto comp : enumerateExtraChildrens())
		{
			if (comp->hasStoryBoard() && comp->isStoryBoardRunning())
				comp->deselectStoryboard(true);
		}
	}
}

void GridTileComponent::startVideo()
{
	if (mVideo != nullptr)
	{
		// Inform video component about size before staring in order to be able to use OptimizeVideo parameter
		const EsTileLook& look = mOptions->looks[ES_TILE_SELECTED];
		if (look.pictures[ES_TILE_PICTURE].fit == ES_TILE_COVER)
			mVideo->setMinSize(look.size[0], look.size[1]);
		else
			mVideo->setResize(look.size[0], look.size[1]);

		mVideo->setVideo(mVideoPath, false);
	}
}

void GridTileComponent::stopVideo()
{
	if (mVideo != nullptr)
		mVideo->setVideo("");
}
