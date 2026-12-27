#include "guis/GuiMetaDataEd.h"

#include "FileData.h"
#include "components/TextComponent.h"
#include "es_rust.h"

void GuiMetaDataEd::setupRows()
{
	const bool isFolder = mScraperParams.game->getType() != GAME;
	es_metadata_rows(isFolder, this, [](void* page, uint8_t id, EsMetadataEditor editor)
	    {
		for (const auto& decl : MetaDataList::getMDD())
			if (decl.id == id)
				static_cast<GuiMetaDataEd*>(page)->addRow(decl, editor); });
}

// The name on one side, and on the other what changes the value
void GuiMetaDataEd::addRow(const MetaDataDecl& decl, EsMetadataEditor editor)
{
	ComponentListRow row;
	const auto label = addLabel(row, decl, editor);

	switch (editor)
	{
	case ES_EDITOR_TAGS:
	case ES_EDITOR_GENRES:
		addList(row, decl, editor == ES_EDITOR_GENRES);
		break;
	case ES_EDITOR_LINE:
	case ES_EDITOR_PARAGRAPH:
		addText(row, decl, editor == ES_EDITOR_PARAGRAPH);
		break;
	case ES_EDITOR_SWITCH:
	case ES_EDITOR_STARS:
	case ES_EDITOR_DATE:
	case ES_EDITOR_ELAPSED:
		addValue(row, decl, editor, label->getSize().y() * 0.71f);
		break;
	default:
		addPath(row, decl, editor);
	}

	mList->addRow(row);
	mRows.back().show(mMetaData->get(decl.id, false));   // the row is placed without it
}
