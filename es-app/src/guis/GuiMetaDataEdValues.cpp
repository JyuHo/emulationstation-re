#include "guis/GuiMetaDataEd.h"

#include "components/DateTimeEditComponent.h"
#include "components/RatingComponent.h"
#include "components/SwitchComponent.h"
#include "es_rust.h"
#include "renderers/Renderer.h"

static std::shared_ptr<GuiComponent> makeValue(Window* window, EsMetadataEditor editor)
{
	if (editor == ES_EDITOR_SWITCH)
		return std::make_shared<SwitchComponent>(window);
	if (editor == ES_EDITOR_STARS)
		return std::make_shared<RatingComponent>(window);
	return std::make_shared<DateTimeEditComponent>(window, editor == ES_EDITOR_ELAPSED ? DateTimeEditComponent::DISP_RELATIVE_TO_NOW : DateTimeEditComponent::DISP_DATE);
}

void GuiMetaDataEd::addValue(ComponentListRow& row, const MetaDataDecl& decl, EsMetadataEditor editor, float height)
{
	const auto shown = makeValue(mWindow, editor);
	if (editor == ES_EDITOR_STARS)
		shown->setSize(0, height);
	row.addElement(shown, false);

	if (editor == ES_EDITOR_STARS || editor == ES_EDITOR_DATE)
	{
		const auto spacer = std::make_shared<GuiComponent>(mWindow);
		spacer->setSize(Renderer::getScreenWidth() * 0.0025f, 0);
		row.addElement(spacer, false);

		// not for the spacer
		row.input_handler = [target = shown.get()](InputConfig* config, Input input)
		{ return target->input(config, input); };
	}
	follow(decl, shown);
}

// The page reads and writes the value of this component
void GuiMetaDataEd::follow(const MetaDataDecl& decl, const std::shared_ptr<GuiComponent>& shown)
{
	const auto value = [shown]
	{ return shown->getValue(); };
	const auto show = [shown](const std::string& value)
	{ shown->setValue(value); };
	mRows.push_back({ decl.id, value, show });
}
