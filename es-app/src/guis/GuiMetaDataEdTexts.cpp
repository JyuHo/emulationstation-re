#include "guis/GuiMetaDataEd.h"

#include "GameVersions.h"
#include "LocaleES.h"
#include "Settings.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "es_rust.h"
#include "es_rust_ui_finish.h"
#include "guis/GuiFileBrowser.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

static std::string nameOf(const MetaDataDecl& decl, EsMetadataEditor editor)
{
	if (editor == ES_EDITOR_TAGS)
		return _("TAGS");
	return editor == ES_EDITOR_GENRES ? _("GENRES") : decl.displayName;
}

std::shared_ptr<GuiComponent> GuiMetaDataEd::addLabel(ComponentListRow& row, const MetaDataDecl& decl, EsMetadataEditor editor)
{
	const auto& theme = ThemeData::getMenuTheme();
	auto label = std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(nameOf(decl, editor)), theme->Text.font, theme->Text.color,
	    EsLocale::isRTL() ? Alignment::ALIGN_RIGHT : Alignment::ALIGN_LEFT);
	row.addElement(label, true);
	return label;
}

std::shared_ptr<GuiComponent> GuiMetaDataEd::addTextWithArrow(ComponentListRow& row)
{
	const auto& theme = ThemeData::getMenuTheme();
	auto text = std::make_shared<TextComponent>(mWindow, "", theme->Text.font, theme->Text.color, EsLocale::isRTL() ? Alignment::ALIGN_LEFT : Alignment::ALIGN_RIGHT);
	row.addElement(text, true);

	auto spacer = std::make_shared<GuiComponent>(mWindow);
	spacer->setSize(Renderer::getScreenWidth() * 0.005f, 0);
	row.addElement(spacer, false);

	auto arrow = std::make_shared<ImageComponent>(mWindow);
	arrow->setImage(theme->Icons.arrow);
	arrow->setResize(Vector2f(0, theme->Text.font->getLetterHeight()));
	row.addElement(arrow, false);
	return text;
}

void GuiMetaDataEd::addText(ComponentListRow& row, const MetaDataDecl& decl, bool isMultiLine)
{
	const auto text = addTextWithArrow(row);
	row.makeAcceptInputHandler([this, text, title = decl.displayPrompt, isMultiLine]
	    {
		const auto accept = [text](const std::string& value)
		{ text->setValue(value); };
		const EsTextEditorKind editor = es_text_editor_kind(false, false, Settings::getInstance()->getBool("UseOSK"));
		if (editor == EsTextEditorKind::OnScreenKeyboard)
			mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, title, text->getValue(), accept, isMultiLine));
		else
			mWindow->pushGui(new GuiTextEditPopup(mWindow, title, text->getValue(), accept, isMultiLine)); });
	follow(decl, text);
}

// The path is shown from the folder of the system
void GuiMetaDataEd::addPath(ComponentListRow& row, const MetaDataDecl& decl, EsMetadataEditor editor)
{
	// A parent is one of the games of the system
	const auto extensions = editor == ES_EDITOR_PARENT ? GameVersions::parentExtensions(mScraperParams.game) : std::set<std::string>();
	const EsMetadataFileBrowser browser = es_metadata_file_browser(editor, !extensions.empty());
	const auto types = browser == ES_METADATA_VIDEO ? GuiFileBrowser::FileTypes::VIDEO
	    : browser == ES_METADATA_DOCUMENT           ? static_cast<GuiFileBrowser::FileTypes>(GuiFileBrowser::FileTypes::IMAGES | GuiFileBrowser::FileTypes::MANUALS)
	    : browser == ES_METADATA_FILES              ? GuiFileBrowser::FileTypes::FILES
	                                                : GuiFileBrowser::FileTypes::IMAGES;

	const auto text = addTextWithArrow(row);
	row.makeAcceptInputHandler([this, text, extensions, types, name = decl.displayName]
	    {
		const std::string root = mMetaData->getRelativeRootPath();
		const auto accept = [text, root](const std::string& path)
		{ text->setValue(Utils::FileSystem::createRelativePath(path, root, true)); };

		std::string path = text->getValue();
		if (!path.empty())
			path = Utils::FileSystem::resolveRelativePath(path, root, true);

		const std::string folder = extensions.empty() ? Utils::FileSystem::getParent(path) : root;
		mWindow->pushGui(new GuiFileBrowser(mWindow, folder, path, types, accept, name + " - " + mMetaData->getName(), extensions)); });
	follow(decl, text);
}
