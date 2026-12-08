#include "guis/GuiMetaDataEd.h"
#include "Window.h"

#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "Settings.h"
#include "ThemeData.h"
#include "LocaleES.h"
#include "renderers/Renderer.h"

std::shared_ptr<GuiComponent> GuiMetaDataEd::createTextEditor(ComponentListRow& row, const MetaDataDecl& decl, const std::shared_ptr<TextComponent>& label)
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

	bool multiLine = decl.type == MD_MULTILINE_STRING;
	const std::string title = decl.displayPrompt;
	auto updateVal = [ed](const std::string& newVal)
	{ ed->setValue(newVal); };   // ok callback (apply new value to ed)
	row.makeAcceptInputHandler([this, title, ed, updateVal, multiLine]
	    {
		if (Settings::getInstance()->getBool("UseOSK"))
			mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, title, ed->getValue(), updateVal, multiLine));
		else
			mWindow->pushGui(new GuiTextEditPopup(mWindow, title, ed->getValue(), updateVal, multiLine)); });

	return ed;
}
