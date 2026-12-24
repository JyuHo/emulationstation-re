#pragma once
#ifndef ES_APP_META_DATA_INTERNAL_H
#define ES_APP_META_DATA_INTERNAL_H

#include "es_rust.h"

#include <optional>
#include <string>

// What the files MetaData*.cpp share to call Rust
namespace MetaDataDetail
{
	// The disk, the home folder and the time zone. It must not be kept
	EsMetadataHost host();

	// Null when the game has no system
	class Folder
	{
	  public:
		explicit Folder(const std::string* folder);

		const EsText* get() const
		{
			return mText ? &*mText : nullptr;
		}

	  private:
		std::optional<EsText> mText;
	};
}   // namespace MetaDataDetail

#endif   // ES_APP_META_DATA_INTERNAL_H
