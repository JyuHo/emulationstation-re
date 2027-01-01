#pragma once
#ifndef ES_CORE_WINDOW_STORAGE_SUPPORT_H
#define ES_CORE_WINDOW_STORAGE_SUPPORT_H

// Texts and callback glue shared between WindowStorage.cpp and WindowStorageSupport.cpp.

#include "es_rust_window_storage.h"

#include <string>

namespace storage_support
{
	struct ReplyTexts
	{
		std::string message;
		std::string notification;
		std::string buttons[3];
		std::string mountPoint;
		std::string deviceName;
		std::string uniqueId;
	};

	void sayText(void* context, EsStorageMessage message, void* out, EsAppend append) noexcept;
	void collectText(void* context, EsStorageField field, size_t index, EsText text) noexcept;
}   // namespace storage_support

#endif   // ES_CORE_WINDOW_STORAGE_SUPPORT_H
