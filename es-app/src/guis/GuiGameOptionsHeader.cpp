#include "guis/GuiGameOptions.h"

#include "components/ImageComponent.h"
#include "utils/FileSystemUtil.h"

void GuiGameOptions::setupHeader()
{
	auto logo = mGame->getMarqueePath();
	if (Utils::FileSystem::exists(logo))
	{
		auto image = std::make_shared<ImageComponent>(mWindow, true);   // image expire immediately
		image->setIsLinear(true);
		image->setImage(logo);
		mMenu.setSubTitle("fake");
		mMenu.setTitleImage(image, true);
	}

	addChild(&mMenu);
}
