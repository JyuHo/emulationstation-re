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
		// They stay on the graphics card when ES comes back from a game
		const auto keep = [](const auto& resource)
		{
			if (resource != nullptr)
				resource->keepOnce();
		};
		const auto keepOnce = [&keep](GuiComponent* p)
		{
			if (p->isKindOf<TextComponent>())
				keep(((TextComponent*)p)->getFont());

			if (p->isKindOf<ImageComponent>())
				keep(((ImageComponent*)p)->getTexture());

			if (p->isKindOf<NinePatchComponent>())
				keep(((NinePatchComponent*)p)->getTexture());
		};

		keepOnce(&mText);
		keepOnce(&mBackground);

		for (auto extra : mExtras)
		{
			keepOnce(extra);
			for (auto im : extra->enumerateExtraChildrens())
				keepOnce(im);
		}
	}

	std::stable_sort(mExtras.begin(), mExtras.end(), [](GuiComponent* a, GuiComponent* b)
	    { return b->getZIndex() > a->getZIndex(); });
}
