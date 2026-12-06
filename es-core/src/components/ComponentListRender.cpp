#include "components/ComponentList.h"
#include "components/ComponentListRenderHelpers.h"

#include "Settings.h"
#include "ThemeData.h"
#include "components/TextComponent.h"
#include "math/Misc.h"
#include "renderers/Renderer.h"

void ComponentList::render(const Transform4x4f& parentTrans)
{
	if (!size())
		return;

	float opacity = getOpacity() / 255.0;
	const auto& menuTheme = ThemeData::getMenuTheme();
	unsigned int selectedColor = menuTheme->Text.selectedColor;
	unsigned int separatorColor = menuTheme->Text.separatorColor;
	unsigned int textColor = menuTheme->Text.color;

	Transform4x4f trans = parentTrans * getTransform();

	// clip everything to be inside our bounds
	Vector3f dim(mSize.x(), mSize.y(), 0);
	dim = trans * dim - trans.translation();

	Renderer::pushClipRect(trans.translation().x(), trans.translation().y(), Math::round(dim.x()), Math::round(dim.y() + 1));

	// scroll the camera
	trans.translate(Vector3f(0, -Math::round(mCameraOffset), 0));

	float y = 0;

	std::vector<float> rowHeights(mEntries.size(), -1.0f);
	std::vector<bool> rowGroups(mEntries.size(), false);
	std::vector<GuiComponent*> drawAfterCursor;

	for (unsigned int i = 0; i < mEntries.size(); i++)
	{
		auto& entry = mEntries.at(i);

		float rowHeight = getRowHeight(entry.data);
		rowHeights[i] = rowHeight;
		rowGroups[i] = entry.data.group;

		if (y - mCameraOffset + rowHeight >= 0)
		{
			renderComponentListRowBackground(trans, mSelectorBarOffset, mSize.x(), y, rowHeight, opacity,
			    !mReadOnly && mFocused && entry.data.selectable && (int)i == mCursor,
			    !mReadOnly && (int)i == mHotRow);

			for (auto& element : entry.data.elements)
			{
				if (!mReadOnly && Settings::DebugMouse() && (int)i == mHotRow)
					element.component->setColor(0xFFFF00FF);
				else if (entry.data.group)
					element.component->setColor(menuTheme->Group.color);
				else
				{
					if (!mReadOnly && entry.data.selectable && mFocused && (int)i == mCursor)
						element.component->setColor(selectedColor);
					else
						element.component->setColor(textColor);
				}

				if (element.component->isKindOf<TextComponent>())
					drawAfterCursor.push_back(element.component.get());
				else
					element.component->render(trans);
			}
		}

		y += rowHeight;
		if (y - mCameraOffset > mSize.y())
			break;
	}

	for (auto it : drawAfterCursor)
		it->render(trans);

	renderComponentListSeparators(trans, rowHeights, rowGroups, mSize.x(), mSize.y(), mCameraOffset, opacity, separatorColor, menuTheme->Group.separatorColor);

	Renderer::popClipRect();

	if (mScrollbar.isEnabled() && mEntries.size() > 0)
	{
		mScrollbar.setContainerBounds(getPosition(), getSize());
		mScrollbar.setRange(0, getTotalRowHeight(), mSize.y());
		mScrollbar.setScrollPosition(mCameraOffset);
		mScrollbar.render(parentTrans);
	}
}
