// Per-system extras.
//
// Extras are theme-defined components shown next to the carousel. They are
// loaded lazily around the cursor so moving one step does not pay the cost of
// decoding every system background and video.
#include "views/SystemView.h"

#include "animations/LambdaAnimation.h"
#include "guis/GuiMsgBox.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include "Log.h"
#include "Scripting.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "LocaleES.h"
#include "ApiSystem.h"
#include "SystemConf.h"
#include "guis/GuiMenu.h"
#include "AudioManager.h"
#include "Log.h"
#include "components/VideoComponent.h"
#include "components/VideoVlcComponent.h"
#include "guis/GuiNetPlay.h"
#include "SystemRandomPlaylist.h"
#include "playlists/M3uPlaylist.h"
#include "CollectionSystemManager.h"
#include "resources/TextureDataManager.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "TextToSpeech.h"
#include "BindingManager.h"
#include "guis/GuiRetroAchievements.h"
#include "components/CarouselComponent.h"

void SystemView::setExtraRequired(SystemViewData& data, bool required)
{
	auto setTexture = [](GuiComponent* extra, const std::function<void(std::shared_ptr<TextureResource>)>& func)
	{
		if (extra->isKindOf<ImageComponent>())
		{
			auto tex = ((ImageComponent*)extra)->getTexture();
			if (tex != nullptr)
				func(tex);
		}
	};

	// Disable unloading for textures that will have to display
	for (GuiComponent* extra : data.backgroundExtras)
		setTexture(extra, [required](const std::shared_ptr<TextureResource>& x)
		    { x->setRequired(required); });
}

void SystemView::ensureTexture(GuiComponent* extra, TextureLoadMode mode)
{
	if (extra == nullptr)
		return;

	ImageComponent* image = dynamic_cast<ImageComponent*>(extra);
	if (image != nullptr)
	{
		auto tex = image->getTexture();
		if (tex == nullptr || tex->isLoaded())
			return;

		tex->reload(mode);
	}

	for (auto child : extra->enumerateExtraChildrens())
	{
		image = dynamic_cast<ImageComponent*>(child);
		if (image != nullptr)
		{
			auto tex = image->getTexture();
			if (tex == nullptr)
				return;

			tex->reload(mode);
		}
	}
}

void SystemView::preloadExtraNeighbours(int cursor)
{
	// Make sure near textures are in at top position & will be released last if VRAM is required
	int distances[] = { -2, 2, -1, 1, 0 };

	for (int dx = 0; dx < 5; dx++)
	{
		int i = cursor + distances[dx];
		int index = i % (int)mEntries.size();
		if (index < 0)
			index += (int)mEntries.size();

		TextureLoadMode loadMode = abs(distances[dx]) <= 1 ? TextureLoadMode::STANDARD : TextureLoadMode::LOADNOMOVETOTOP;

		auto carousel = mCarousel.asCarousel();
		if (carousel)
		{
			auto logo = carousel->getLogo(index);
			if (logo)
				ensureTexture(logo.get(), loadMode);
		}

		SystemViewData& entry = mEntries.at(index);
		for (auto extra : entry.backgroundExtras)
			ensureTexture(extra, loadMode);
	}
}

// Draw background extras
void SystemView::updateExtras(const std::function<void(GuiComponent*)>& func)
{
	for (auto& entry : mEntries)
		for (auto extra : entry.backgroundExtras)
			func(extra);
}

void SystemView::activateExtras(int cursor, bool activate)
{
	if (cursor < 0 || cursor >= (int)mEntries.size())
		return;

	bool show = activate && isShowing() && !mScreensaverActive && !mDisable;

	if (show)
		preloadExtraNeighbours(cursor);

	SystemViewData& data = mEntries.at(cursor);
	for (unsigned int j = 0; j < data.backgroundExtras.size(); j++)
	{
		GuiComponent* extra = data.backgroundExtras[j];

		if (show && activate)
		{
			ensureTexture(extra, TextureLoadMode::STANDARD);
			extra->onShow();
		}
		else
			extra->onHide();
	}

	setExtraRequired(data, activate);
}
