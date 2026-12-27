#include "components/MenuComponent.h"
#include "components/ButtonComponent.h"
#include "components/ImageComponent.h"
#include "ThemeData.h"
#include "components/MenuScreen.h"

// The button grid gives every button its natural width plus the theme padding;
// its second row reserves the space for the drop shadow.
void MenuComponent::clearButtons()
{
	mButtons.clear();
	updateGrid();
	updateSize();
}

void MenuComponent::addButton(const std::string& name, const std::string& helpText, const std::function<void()>& callback)
{
	mButtons.push_back(std::make_shared<ButtonComponent>(mWindow, Utils::String::toUpper(name), helpText, callback));
	updateGrid();
	updateSize();
}

void MenuComponent::setButtonGrid(const std::shared_ptr<GuiComponent>& grid)
{
	if (mButtonGrid)
		mGrid.removeEntry(mButtonGrid);

	mButtonGrid.reset();

	if (grid)
	{
		mButtonGrid = grid;
		mGrid.setEntry(mButtonGrid, Vector2i(0, 3), true, false, Vector2i(1, 1), GridFlags::BORDER_TOP);
	}
}

void MenuComponent::updateGrid()
{
	if (mButtonGrid)
		mGrid.removeEntry(mButtonGrid);

	mButtonGrid.reset();

	if (mButtons.size())
	{
		mButtonGrid = makeButtonGrid(mWindow, mButtons);
		mGrid.setEntry(mButtonGrid, Vector2i(0, 3), true, false, Vector2i(1, 1), GridFlags::BORDER_TOP);
	}
}

static std::vector<float> widthsOf(const std::vector<std::shared_ptr<ButtonComponent>>& buttons)
{
	std::vector<float> widths;
	widths.reserve(buttons.size());
	for (const auto& button : buttons)
		widths.push_back(button->getSize().x());
	return widths;
}

std::shared_ptr<ComponentGrid> makeButtonGrid(Window* window, const std::vector<std::shared_ptr<ButtonComponent>>& buttons)
{
	std::shared_ptr<ComponentGrid> buttonGrid = std::make_shared<ComponentGrid>(window, Vector2i((int)buttons.size(), 2));

	const std::vector<float> widths = widthsOf(buttons);
	std::vector<float> parts(widths.size());
	const EsMenuButtons row = es_menu_button_row(menuScreen(), { widths.data(), widths.size() }, buttons.at(0)->getSize().y(), parts.data());
	for (int i = 0; i < (int)buttons.size(); i++)
	{
		buttonGrid->setEntry(buttons.at(i), Vector2i(i, 0), true, false);
		buttonGrid->setColWidthPerc(i, parts[i]);
	}

	buttonGrid->setSize(row.size[0], row.size[1]);
	buttonGrid->setRowHeightPerc(1, row.shadow);   // spacer row to deal with dropshadow to make buttons look centered

	return buttonGrid;
}

std::shared_ptr<ComponentGrid> makeVerticalButtonGrid(Window* window, const std::vector<std::shared_ptr<ButtonComponent>>& buttons)
{
	std::shared_ptr<ComponentGrid> buttonGrid = std::make_shared<ComponentGrid>(window, Vector2i(1, (int)buttons.size()));

	const std::vector<float> widths = widthsOf(buttons);
	const EsMenuButtons column = es_menu_button_column(menuScreen(), { widths.data(), widths.size() }, buttons.at(0)->getSize().y());
	for (int i = 0; i < (int)buttons.size(); i++)
	{
		buttons.at(i)->setSize(column.width, buttons.at(i)->getSize().y());
		buttonGrid->setEntry(buttons.at(i), Vector2i(0, i), true, false);
	}

	buttonGrid->setSize(column.size[0], column.size[1]);

	return buttonGrid;
}

std::shared_ptr<ImageComponent> makeArrow(Window* window)
{
	const auto& menuTheme = ThemeData::getMenuTheme();

	auto bracket = std::make_shared<ImageComponent>(window);
	bracket->setImage(ThemeData::getMenuTheme()->Icons.arrow);   // ":/arrow.svg");
	bracket->setColorShift(menuTheme->Text.color);
	bracket->setResize(0, round(menuTheme->Text.font->getLetterHeight()));

	return bracket;
}
