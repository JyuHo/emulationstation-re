#include "guis/GuiMetaDataEd.h"

#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "guis/GuiFileBrowser.h"
#include "GameVersions.h"
#include "ThemeData.h"
#include "utils/FileSystemUtil.h"
#include "LocaleES.h"
#include "renderers/Renderer.h"

// A path value is edited through the file browser. The stored value stays
// relative to the gamelist root whenever possible.
std::shared_ptr<GuiComponent> GuiMetaDataEd::createPathEditor(ComponentListRow& row, const MetaDataDecl& decl, const std::shared_ptr<TextComponent>& label)
{
	const auto& theme = ThemeData::getMenuTheme();
	auto ed = std::make_shared<TextComponent>(mWindow, "", theme->Text.font, theme->Text.color, EsLocale::isRTL() ? Alignment::ALIGN_LEFT : Alignment::ALIGN_RIGHT);
	row.addElement(ed, true);

	auto spacer = std::make_shared<GuiComponent>(mWindow);
	spacer->setSize(Renderer::getScreenWidth() * 0.005f, 0);
	row.addElement(spacer, false);

	auto bracket = std::make_shared<ImageComponent>(mWindow);
	bracket->setImage(ThemeData::getMenuTheme()->Icons.arrow);
	bracket->setResize(Vector2f(0, label->getFont()->getLetterHeight()));
	row.addElement(bracket, false);

	const std::string relativePath = mMetaData->getRelativeRootPath();
	// Videos and manuals get their own filters; every other path defaults to
	// images.
	GuiFileBrowser::FileTypes type = GuiFileBrowser::FileTypes::IMAGES;

	if (decl.key == "video")
		type = GuiFileBrowser::FileTypes::VIDEO;
	else if (decl.key == "manual" || decl.key == "magazine" || decl.key == "map")
		type = (GuiFileBrowser::FileTypes)(GuiFileBrowser::FileTypes::IMAGES | GuiFileBrowser::FileTypes::MANUALS);

	// A parent game is picked among the system's games, from the gamelist root
	auto extensions = decl.key == "parent" ? GameVersions::parentExtensions(mScraperParams.game) : std::set<std::string>();
	if (!extensions.empty())
		type = GuiFileBrowser::FileTypes::FILES;

	// The browser returns an absolute path; convert it back before showing it.
	auto updateVal = [ed, relativePath](const std::string& newVal)
	{
		auto val = Utils::FileSystem::createRelativePath(newVal, relativePath, true);
		ed->setValue(val);
	};

	row.makeAcceptInputHandler([this, type, ed, decl, updateVal, relativePath, extensions]
	    {
		std::string filePath = ed->getValue();
		if (!filePath.empty())
			filePath = Utils::FileSystem::resolveRelativePath(filePath, relativePath, true);

		std::string dir = extensions.empty() ? Utils::FileSystem::getParent(filePath) : relativePath;
		std::string title = decl.displayName + " - " + mMetaData->getName();
		mWindow->pushGui(new GuiFileBrowser(mWindow, dir, filePath, type, updateVal, title, extensions)); });

	return ed;
}
