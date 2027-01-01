#include "Splash.h"

#include "BindingManager.h"
#include "ThemeData.h"
#include "components/ImageComponent.h"
#include "components/NinePatchComponent.h"
#include "components/TextComponent.h"
#include "es_rust_splash.h"
#include "resources/ResourceManager.h"
#include "resources/TextureResource.h"

// Builds the splash extras and optionally binds them to a runtime variable
// (game name, system name) for the game splash. The binding, resource-keeping
// and z-index order rules live in es-utils/src/splash.rs (es_rust_splash.h);
// reloadable fonts and textures are released afterwards so the splash does not
// keep the theme cache alive while a game is running.
void Splash::setupBindings(const std::shared_ptr<ThemeData>& theme, Window* window, IBindable* bindable, bool fullScreenBackGround)
{
	mExtras = ThemeData::makeExtras(theme, "splash", window, true);

	if (es_splash_bindings(bindable != nullptr, fullScreenBackGround))
	{
		mBackground.setExtraType(ExtraType::EXTRA);   // Enable binding
		BindingManager::updateBindings(&mBackground, bindable);

		mText.setExtraType(ExtraType::EXTRA);   // Enable binding
		BindingManager::updateBindings(&mText, bindable);

		for (auto extra : mExtras)
			BindingManager::updateBindings(extra, bindable);
	}

	if (es_splash_keeps_resources(fullScreenBackGround))
	{
		// They stay on the graphics card when ES comes back from a game
		const auto keep = [](const auto& resource)
		{
			if (resource != nullptr)
				resource->keepOnce();
		};
		const auto keepOnce = [&keep](GuiComponent* p)
		{
			const uint8_t kind = es_splash_keep_kind(p->isKindOf<TextComponent>(), p->isKindOf<ImageComponent>(), p->isKindOf<NinePatchComponent>());
			if (kind & ES_SPLASH_KEEP_FONT)
				keep(((TextComponent*)p)->getFont());

			if (kind & ES_SPLASH_KEEP_IMAGE)
				keep(((ImageComponent*)p)->getTexture());

			if (kind & ES_SPLASH_KEEP_NINEPATCH)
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

	sortExtras();
}
