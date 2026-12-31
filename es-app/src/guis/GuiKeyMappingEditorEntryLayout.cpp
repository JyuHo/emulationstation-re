#include "guis/GuiKeyMappingEditorEntry.h"
#include "guis/GuiKeyMappingEditorMetrics.h"
#include "es_rust_ui_more.h"

void GuiKeyMappingEditorEntry::layoutColumns()
{
	// Icons use the text height as reference and keep their aspect ratio.
	float h = mText->getSize().y();
	const EsKeyEntryLayout layout = es_key_entry_layout(h, mImageCombi != nullptr, WINDOW_WIDTH);

	mImage->setMaxSize(layout.iconMaxWidth, layout.iconMaxHeight);
	mImage->setPadding(Vector4f(8, 8, 8, 8));
	setColWidthPerc(0, layout.iconPercent, false);

	// A combination inserts a narrow column for its second icon and shifts the labels one column to the right.
	if (mImageCombi != nullptr)
	{
		mImageCombi->setMaxSize(layout.iconMaxWidth, layout.iconMaxHeight);
		mImageCombi->setPadding(Vector4f(8, 8, 8, 8));
		setColWidthPerc(1, layout.iconPercent, false);
		setColWidthPerc(2, layout.spacerPercent, false);
	}
	else
		setColWidthPerc(1, layout.spacerPercent, false);

	// The label gets 42% of the row minus the fixed columns; the last column keeps a constant share for the current targets.
	setColWidthPerc(layout.titleColumn, layout.titlePercent, false);
	setColWidthPerc(layout.titleColumn + 2, layout.targetsPercent, false);

	setSize(0, layout.rowHeight);
}
