#include "guis/GuiKeyMappingEditorEntry.h"
#include "guis/GuiKeyMappingEditorMetrics.h"

void GuiKeyMappingEditorEntry::layoutColumns()
{
	// Icons use the text height as reference and keep their aspect ratio.
	float h = mText->getSize().y();
	mImage->setMaxSize(h, h * 0.80f);
	mImage->setPadding(Vector4f(8, 8, 8, 8));

	// Accumulate the fixed columns (icons and spacer) before giving the rest of
	// the width to the action label.
	int titleCol = 2;
	float w = h * 1.15f / WINDOW_WIDTH;
	setColWidthPerc(0, h * 1.15f / WINDOW_WIDTH, false);

	if (mImageCombi != nullptr)
	{
		mImageCombi->setMaxSize(h, h * 0.80f);
		mImageCombi->setPadding(Vector4f(8, 8, 8, 8));

		w += h * 1.15f / WINDOW_WIDTH;
		setColWidthPerc(1, h * 1.15f / WINDOW_WIDTH, false);

		w += 0.015f;
		setColWidthPerc(2, 0.015f, false);

		titleCol++;
	}
	else
	{
		w += 0.015f;
		setColWidthPerc(1, 0.015f, false);
	}

	// The label gets 42% of the row minus the fixed columns; the last column
	// keeps a constant share for the current targets.
	float ww = WINDOW_WIDTH;
	float titleWidth = (ww * (0.42f - w)) / ww;
	setColWidthPerc(titleCol, titleWidth, false);

	setColWidthPerc(titleCol + 2, 0.32f, false);

	setSize(0, mText->getSize().y() * 1.0f);
}
