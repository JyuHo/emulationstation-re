#include "GuiGameOptions.h"

#include "CollectionSystemManager.h"
#include "PlatformId.h"
#include "ZaparooSupport.h"

GuiGameOptions::GuiGameOptions(Window* window, FileData* game)
    : GuiComponent(window),
      mMenu(window, game->getName())
{
	mHasAdvancedGameOptions = false;

	mGame = game;
	mSystem = game->getSystem();

	const bool isImageViewer = game->getSourceFileData()->getSystem()->hasPlatformId(PlatformIds::IMAGEVIEWER);
	const bool hasZaparoo = Zaparoo::isZaparooEnabled();
	const bool isCustomCollection = (mSystem->isCollection() && game->getType() == FOLDER && CollectionSystemManager::get()->isCustomCollection(mSystem->getName()));

	// Each section appends its own group to the same menu; the order below is
	// the order the options appear in.
	setupHeader();
	setupVersionsSection();
	setupMediaSection();
	setupGameSection(isImageViewer);
	setupZaparooSection(hasZaparoo);
	setupCollectionsSection(isCustomCollection);
	setupOptionsSection(isImageViewer, isCustomCollection);
	setupSize();
}

GuiGameOptions::~GuiGameOptions()
{
	mWindow->unregisterPostedFunctions(this);   // a pending reopen on another version

	if (mSystem == nullptr)
		return;

	for (const auto& saveFunc : mSaveFuncs)
		saveFunc();
}
