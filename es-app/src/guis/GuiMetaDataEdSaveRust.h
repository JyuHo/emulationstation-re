#pragma once
#ifndef ES_APP_GUIS_GUI_META_DATA_ED_SAVE_RUST_H
#define ES_APP_GUIS_GUI_META_DATA_ED_SAVE_RUST_H

// The values of the rows and the callbacks that GuiMetaDataEd::save and keep give to Rust.

#include "es_rust_ui_theme_meta.h"

#include <cstddef>
#include <string>
#include <vector>

class FileData;
class MetaDataList;

namespace GuiMetaDataSave
{
	// The strings do not move after they are added.
	class Rows
	{
	  public:
		explicit Rows(size_t count);
		void add(size_t id, const std::string& shown, const std::string& stored, const std::string& resolved);
		const EsUiMetadataRow* data() const;
		size_t size() const;

	  private:
		std::vector<std::string> mShown;
		std::vector<std::string> mStored;
		std::vector<std::string> mResolved;
		std::vector<EsUiMetadataRow> mRows;
	};

	struct KeepTarget
	{
		MetaDataList* metaData;
		FileData* game;
	};

	void keepSet(void* context, size_t id, EsText value);
	void keepCopy(void* context, size_t id, EsText path, EsText root, void* out, EsAppend append);
}   // namespace GuiMetaDataSave

#endif   // ES_APP_GUIS_GUI_META_DATA_ED_SAVE_RUST_H
