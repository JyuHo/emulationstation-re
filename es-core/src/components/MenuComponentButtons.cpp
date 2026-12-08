#include "components/MenuComponent.h"
#include "components/ButtonComponent.h"
#include "components/ImageComponent.h"
#include "ThemeData.h"
#include "components/MenuComponentMetrics.h"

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

std::shared_ptr<ComponentGrid> makeButtonGrid(Window* window, const std::vector<std::shared_ptr<ButtonComponent>>& buttons)
{
	std::shared_ptr<ComponentGrid> buttonGrid = std::make_shared<ComponentGrid>(window, Vector2i((int)buttons.size(), 2));

	float buttonGridWidth = (float)BUTTON_GRID_HORIZ_PADDING * buttons.size();   // initialize to padding
	for (int i = 0; i < (int)buttons.size(); i++)
	{
		buttonGrid->setEntry(buttons.at(i), Vector2i(i, 0), true, false);
		buttonGridWidth += buttons.at(i)->getSize().x();
	}
	for (unsigned int i = 0; i < buttons.size(); i++)
	{
		buttonGrid->setColWidthPerc(i, (buttons.at(i)->getSize().x() + BUTTON_GRID_HORIZ_PADDING) / buttonGridWidth);
	}

	buttonGrid->setSize(buttonGridWidth, buttons.at(0)->getSize().y() + BUTTON_GRID_VERT_PADDING + 2);
	buttonGrid->setRowHeightPerc(1, 2 / buttonGrid->getSize().y());   // spacer row to deal with dropshadow to make buttons look centered

	return buttonGrid;
}

std::shared_ptr<ComponentGrid> makeVerticalButtonGrid(Window* window, const std::vector<std::shared_ptr<ButtonComponent>>& buttons)
{
	std::shared_ptr<ComponentGrid> buttonGrid = std::make_shared<ComponentGrid>(window, Vector2i(1, (int)buttons.size()));

	float buttonWidth = 0;
	for (auto& button : buttons)
		buttonWidth = Math::max(buttonWidth, button->getSize().x());

	for (int i = 0; i < (int)buttons.size(); i++)
	{
		buttons.at(i)->setSize(buttonWidth, buttons.at(i)->getSize().y());
		buttonGrid->setEntry(buttons.at(i), Vector2i(0, i), true, false);
	}

	float rowHeight = buttons.at(0)->getSize().y() + BUTTON_GRID_VERT_PADDING / 2;
	buttonGrid->setSize(buttonWidth + BUTTON_GRID_HORIZ_PADDING, rowHeight * (float)buttons.size() + BUTTON_GRID_VERT_PADDING / 2);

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
