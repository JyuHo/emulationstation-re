#include "components/ComponentTab.h"

#include "components/TextComponent.h"
#include "Window.h"
#include "LocaleES.h"

#define SELECTOR_PX (Renderer::getScreenWidth() * 0.0025f)

// Drawing for the tab strip: selector bar, tab labels and the optional
// scroll arrows. All coordinates are offset by mCameraOffset so the selected
// tab remains on screen; text is rendered after the selector so the highlight
// sits behind the label.
void ComponentTab::render(const Transform4x4f& parentTrans)
{
	if (!size())
		return;

	auto menuTheme = ThemeData::getMenuTheme();   // NOLINT
	unsigned int selectorColor = menuTheme->Text.selectorColor;
	unsigned int selectedColor = menuTheme->Title.color;
	unsigned int bgColor = menuTheme->Background.color;
	unsigned int separatorColor = menuTheme->Text.separatorColor;
	bool selectorGradientHorz = menuTheme->Text.selectorGradientType;

	Transform4x4f trans = parentTrans * getTransform();

	// clip everything to be inside our bounds
	Vector3f dim(mSize.x(), mSize.y(), 0);
	dim = trans * dim - trans.translation();

	Renderer::pushClipRect(
	    Vector2i((int)trans.translation().x(), (int)trans.translation().y()),
	    Vector2i((int)Math::round(dim.x()), (int)Math::round(dim.y() + 1)));

	// scroll the camera
	trans.translate(Vector3f(-Math::round(mCameraOffset), 0, 0));

	// draw our entries
	std::vector<GuiComponent*> drawAfterCursor;

	float x = 0;

	for (unsigned int i = 0; i < mEntries.size(); i++)
	{
		auto& entry = mEntries.at(i);

		float tabWidth = getTabWidth(entry.data);

		if ((int)i == mHotTab)
		{
			Renderer::setMatrix(trans);
			Renderer::drawRect(x, 0.0f, tabWidth, mSize.y(), 0x00000010, 0x00000010);
		}

		bool drawAll = (i != (unsigned int)mCursor);
		for (auto it = entry.data.elements.cbegin(); it != entry.data.elements.cend(); it++)
		{
			if (drawAll || it->invert_when_selected)
			{
				it->component->setColor(menuTheme->Text.color);
				it->component->render(trans);
			}
			else
				drawAfterCursor.push_back(it->component.get());
		}

		x += tabWidth;
		if (x - mCameraOffset > mSize.x())
			break;
	}

	// custom rendering
	Renderer::setMatrix(trans);

	const float selectedTabWidth = getTabWidth(mEntries.at(mCursor).data);

	auto& entry = mEntries.at(mCursor);

	if ((selectorColor != bgColor) && ((selectorColor & 0xFF) != 0x00))   // NOLINT
	{
		if (mFocused)
		{
			Renderer::drawRect(mSelectorBarOffset, 0.0f, selectedTabWidth, mSize.y(), bgColor, Renderer::Blend::ZERO, Renderer::Blend::ONE_MINUS_SRC_COLOR);
			Renderer::drawRect(mSelectorBarOffset, 0.0f, selectedTabWidth, mSize.y(), selectorColor, selectorColor, selectorGradientHorz, Renderer::Blend::ONE, Renderer::Blend::ONE);
		}
		else
		{
			Renderer::drawRect(mSelectorBarOffset, mSize.y() - SELECTOR_PX, selectedTabWidth, SELECTOR_PX, bgColor, Renderer::Blend::ZERO, Renderer::Blend::ONE_MINUS_SRC_COLOR);
			Renderer::drawRect(mSelectorBarOffset, mSize.y() - SELECTOR_PX, selectedTabWidth, SELECTOR_PX, selectorColor, selectorColor, selectorGradientHorz, Renderer::Blend::ONE, Renderer::Blend::ONE);
		}
	}

	for (auto& element : entry.data.elements)
	{
		element.component->setColor(selectedColor);
		drawAfterCursor.push_back(element.component.get());
	}

	for (auto it = drawAfterCursor.cbegin(); it != drawAfterCursor.cend(); it++)
		(*it)->render(trans);

	// reset matrix if one of these components changed it
	if (drawAfterCursor.size())
		Renderer::setMatrix(trans);

	// draw separators
	x = 0;
	for (unsigned int i = 0; i < mEntries.size(); i++)
	{
		Renderer::drawRect(x, 0.0f, 1.0f, mSize.y(), separatorColor);
		x += getTabWidth(mEntries.at(i).data);
	}

	Renderer::drawRect(x, 0.0f, 1.0f, mSize.y(), separatorColor);
	Renderer::popClipRect();
}
