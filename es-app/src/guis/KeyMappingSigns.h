#pragma once
#ifndef ES_APP_GUIS_KEY_MAPPING_SIGNS_H
#define ES_APP_GUIS_KEY_MAPPING_SIGNS_H

// The label and the pictures of the buttons of a row of the keyboard mappings, as Rust decides them.

#include "InputConfig.h"
#include "es_rust.h"
#include "es_rust_ui_texts.h"
#include "guis/GuiKeyMappingEditorEntry.h"
#include "guis/UiTextsHost.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

namespace KeyMappingSigns
{
	namespace detail
	{
		inline void displayName(void*, EsText name, void* out, EsAppend append) noexcept
		{
			const std::string label = InputConfig::buttonDisplayName(Utils::RustText::text(name));
			append(out, reinterpret_cast<const uint8_t*>(label.data()), label.size());
		}

		inline void picture(void*, EsText name, void* out, EsAppend append) noexcept
		{
			const std::string path = InputConfig::buttonImage(Utils::RustText::text(name));
			append(out, reinterpret_cast<const uint8_t*>(path.data()), path.size());
		}

		inline void addPicture(void* out, EsText picture) noexcept
		{
			static_cast<std::vector<std::string>*>(out)->push_back(Utils::RustText::text(picture));
		}
	}   // namespace detail

	inline KeyMappingEditorSigns of(const EsKeyRow& row)
	{
		std::vector<EsUiKeyButton> buttons;
		buttons.reserve(row.count);
		for (size_t i = 0; i < row.count; i++)
			buttons.push_back({ row.buttons[i].name, row.buttons[i].label, row.buttons[i].picture });
		static const EsUiKeySignsHost host = { nullptr, detail::displayName, detail::picture, UiTexts::joystick };
		KeyMappingEditorSigns signs;
		es_key_mapping_signs(buttons.data(), buttons.size(), &host, &signs.label, Utils::RustText::append, &signs.pictures, detail::addPicture);
		return signs;
	}
}   // namespace KeyMappingSigns

#endif   // ES_APP_GUIS_KEY_MAPPING_SIGNS_H
