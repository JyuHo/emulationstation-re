#include "guis/GuiMetaDataEd.h"

#include "components/DateTimeEditComponent.h"
#include "components/RatingComponent.h"
#include "components/SwitchComponent.h"
#include "components/TextComponent.h"
#include "resources/Font.h"
#include "ThemeData.h"
#include "utils/StringUtil.h"
#include "LocaleES.h"
#include "renderers/Renderer.h"

#include <cassert>

void GuiMetaDataEd::addStandardRow(const MetaDataDecl& decl)
{
	ComponentListRow row;
	const auto& theme = ThemeData::getMenuTheme();

	auto lbl = std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(decl.displayName), theme->Text.font, theme->Text.color,
	    EsLocale::isRTL() ? Alignment::ALIGN_RIGHT : Alignment::ALIGN_LEFT);
	row.addElement(lbl, true);   // label

	std::shared_ptr<GuiComponent> ed;

	switch (decl.type)
	{
	case MD_BOOL:
		ed = std::make_shared<SwitchComponent>(mWindow);
		row.addElement(ed, false);
		break;

	case MD_RATING:
	{
		ed = std::make_shared<RatingComponent>(mWindow);
		const float height = lbl->getSize().y() * 0.71f;
		ed->setSize(0, height);
		row.addElement(ed, false);

		auto spacer = std::make_shared<GuiComponent>(mWindow);
		spacer->setSize(Renderer::getScreenWidth() * 0.0025f, 0);
		row.addElement(spacer, false);

		// pass input to the actual RatingComponent instead of the spacer
		row.input_handler = std::bind(&GuiComponent::input, ed.get(), std::placeholders::_1, std::placeholders::_2);
		break;
	}

	case MD_DATE:
	{
		ed = std::make_shared<DateTimeEditComponent>(mWindow);
		row.addElement(ed, false);

		auto spacer = std::make_shared<GuiComponent>(mWindow);
		spacer->setSize(Renderer::getScreenWidth() * 0.0025f, 0);
		row.addElement(spacer, false);

		// pass input to the actual DateTimeEditComponent instead of the spacer
		row.input_handler = std::bind(&GuiComponent::input, ed.get(), std::placeholders::_1, std::placeholders::_2);
		break;
	}

	case MD_TIME:
		ed = std::make_shared<DateTimeEditComponent>(mWindow, DateTimeEditComponent::DISP_RELATIVE_TO_NOW);
		row.addElement(ed, false);
		break;

	case MD_PATH:
		ed = createPathEditor(row, decl, lbl);
		break;

	case MD_MULTILINE_STRING:
	default:
		ed = createTextEditor(row, decl, lbl);
		break;
	}

	assert(ed);
	mList->addRow(row);

	ed->setTag(decl.key);
	ed->setValue(mMetaData->get(decl.key, false));
	mEditors.push_back(ed);
}
