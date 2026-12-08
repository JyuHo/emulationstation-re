#include "Splash.h"

#include "BindingManager.h"
#include "ThemeData.h"
#include "components/ImageComponent.h"
#include "components/NinePatchComponent.h"
#include "components/TextComponent.h"
#include "resources/ResourceManager.h"
#include "resources/TextureResource.h"

#include <algorithm>

// Builds the splash extras and optionally binds them to a runtime variable
// (game name, system name) for the game splash. Reloadable fonts and textures
// are released afterwards so the splash does not keep the theme cache alive
// while a game is running.
void Splash::setupBindings(const std::shared_ptr<ThemeData>& theme, Window* window, IBindable* bindable, bool fullScreenBackGround)
{
	mExtras = ThemeData::makeExtras(theme, "splash", window, true);

	if (bindable != nullptr && !fullScreenBackGround)
	{
		mBackground.setExtraType(ExtraType::EXTRA);   // Enable binding
		BindingManager::updateBindings(&mBackground, bindable);

		mText.setExtraType(ExtraType::EXTRA);   // Enable binding
		BindingManager::updateBindings(&mText, bindable);

		for (auto extra : mExtras)
			BindingManager::updateBindings(extra, bindable);
	}

	if (!fullScreenBackGround)
	{
		auto removeReloadable = [](GuiComponent* p)
		{
			if (p->isKindOf<TextComponent>())
				ResourceManager::getInstance()->removeReloadable(((TextComponent*)p)->getFont());

			if (p->isKindOf<ImageComponent>())
				ResourceManager::getInstance()->removeReloadable(((ImageComponent*)p)->getTexture());

			if (p->isKindOf<NinePatchComponent>())
				ResourceManager::getInstance()->removeReloadable(((NinePatchComponent*)p)->getTexture());
		};

		removeReloadable(&mText);
		removeReloadable(&mBackground);

		for (auto extra : mExtras)
		{
			removeReloadable(extra);
			for (auto im : extra->enumerateExtraChildrens())
				removeReloadable(im);
		}
	}

	std::stable_sort(mExtras.begin(), mExtras.end(), [](GuiComponent* a, GuiComponent* b)
	    { return b->getZIndex() > a->getZIndex(); });
}
