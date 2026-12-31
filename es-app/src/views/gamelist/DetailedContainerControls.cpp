#include "DetailedContainer.h"

#include "animations/LambdaAnimation.h"
#include "views/ViewController.h"
#include "FileData.h"
#include "SystemData.h"
#include "LocaleES.h"
#include "LangParser.h"
#include "SaveStateRepository.h"
#include "SystemConf.h"
#include "Window.h"
#include "components/ComponentGrid.h"
#include "components/ImageComponent.h"
#include "components/VideoComponent.h"
#include "utils/FileSystemUtil.h"
#include <set>
#include "BindingManager.h"

#include "components/VideoVlcComponent.h"
#include "es_rust_ui_final_views.h"

void DetailedContainer::updateControls(FileData* file, bool isClearing, int moveBy, bool isDeactivating, bool mediaOnly)
{
	bool state = (file != nullptr);
	if (state)
	{
		if (es_final_loads_themed_extras(state, isClearing, isDeactivating, mediaOnly))
			loadThemedExtras(file);

		if (mFolderView)
		{
			delete mFolderView;
			mFolderView = nullptr;
		}

		updateMedia(file);
		updateIcons(file);
		updateText(file);
	}

	updateAppearance(state, isClearing, moveBy, isDeactivating, mediaOnly);
}
