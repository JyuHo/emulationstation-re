#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "es_rust_ui_final_guards.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

// System region settings: language, keyboard layout and variant.
//
// The language list follows the order of the translation files and keeps right-to-left labels
// readable by letting Font process them when the current locale is left-to-right. Keyboard
// entries come from localectl and are split into layout and variant; changing the layout
// repopulates the variant list before anything is applied. Timezone rows are built only when
// the platform exposes the timezone script, and the clock switch stays next to them.

void GuiMenuPages::addSystemLanguageOptions(GuiSettings* s)
{
	Window* window = mWindow;

	// language choice
	auto language_choice = std::make_shared<OptionListComponent<std::string>>(window, _("LANGUAGE"), false);

	std::string language = SystemConf::getInstance()->get("system.language");
	language_choice->add(_("AUTOMATIC"), "", language.empty());

	for (size_t i = 0; i < es_language_count(); ++i)
	{
		EsText code;
		EsText label;
		bool isRtl = false;
		if (!es_language_at(i, &code, &label, &isRtl))
			continue;

		std::string value = Utils::RustText::text(code);
		std::string text = Utils::RustText::text(label);
		if (isRtl && !EsLocale::isRTL())
			text = Font::processRTLText(text);
		language_choice->add(text, value, es_language_selected(code, Utils::RustText::view(language)));
	}

	s->addWithLabel(_("LANGUAGE (REGION)"), language_choice);
	s->addSaveFunc([language_choice, language, s]
	    {
		if (language_choice->changed() && SystemConf::getInstance()->set("system.language", language_choice->getSelected()))
		{
			FileSorts::reset();
			MetaDataList::initMetadata();

#ifdef HAVE_INTL
			s->setVariable("exitreboot", true);
#endif
			s->setVariable("reloadGuiMenu", true);
		} });
}

void GuiMenuPages::addSystemKeyboardOptions(GuiSettings* s)
{
	Window* window = mWindow;

	// Keyboard layout & variant, as the system has them (localectl)
	if (SystemServices::Keyboard::isAvailable())
	{
		std::string curLayout = SystemServices::Keyboard::currentLayout();
		if (curLayout.empty())
			curLayout = "us";
		std::string curVariant = SystemServices::Keyboard::currentVariant();

		auto keyboard_layout = std::make_shared<OptionListComponent<std::string>>(window, _("KEYBOARD LAYOUT"), false);
		auto keyboard_variant = std::make_shared<OptionListComponent<std::string>>(window, _("KEYBOARD VARIANT"), false);

		// Entries are "code\tlabel"
		struct LayoutList
		{
			OptionListComponent<std::string>* list;
		};
		const auto layouts = SystemServices::Keyboard::layouts();
		const auto layoutViews = Utils::RustText::views(layouts);
		LayoutList layoutList = { keyboard_layout.get() };
		es_keyboard_layouts({ layoutViews.data(), layoutViews.size() }, Utils::RustText::view(curLayout), &layoutList,
		    [](void* out, const EsKeyboardEntry* entry)
		    {
			    auto* list = static_cast<LayoutList*>(out)->list;
			    list->add(Utils::RustText::text(entry->label), Utils::RustText::text(entry->code), entry->selected);
		    });

		// "" is the layout without variant
		auto populateVariants = [keyboard_variant](const std::string& layout, const std::string& selected)
		{
			const auto variants = SystemServices::Keyboard::variants(layout);
			const auto variantViews = Utils::RustText::views(variants);
			struct Choice
			{
				std::string label;
				std::string code;
				bool selected;
			};
			std::vector<Choice> choices;
			bool noneSelected = false;
			es_keyboard_variants({ variantViews.data(), variantViews.size() }, Utils::RustText::view(selected), &noneSelected, &choices,
			    [](void* out, const EsKeyboardEntry* entry)
			    {
				    static_cast<std::vector<Choice>*>(out)->push_back(
				        { Utils::RustText::text(entry->label), Utils::RustText::text(entry->code), entry->selected });
			    });

			keyboard_variant->clear();
			keyboard_variant->add(_("NONE"), "", noneSelected);
			for (const auto& choice : choices)
				keyboard_variant->add(choice.label, choice.code, choice.selected);
			keyboard_variant->invalidate();
		};

		populateVariants(curLayout, curVariant);
		keyboard_layout->setSelectedChangedCallback([populateVariants](const std::string& layout)
		    { populateVariants(layout, ""); });

		std::string kbHelpText = _("Select the physical keyboard layout. A reboot may be required for changes to take full effect.");
		s->addWithDescription(_("KEYBOARD LAYOUT"), kbHelpText, keyboard_layout);
		s->addWithDescription(_("KEYBOARD VARIANT"), kbHelpText, keyboard_variant);

		s->addSaveFunc([window, keyboard_layout, keyboard_variant, curLayout, curVariant, s]
		    {
			std::string layout = keyboard_layout->getSelected();
			std::string variant = keyboard_variant->getSelected();
			if (!es_keyboard_changed(Utils::RustText::view(layout), Utils::RustText::view(variant), Utils::RustText::view(curLayout), Utils::RustText::view(curVariant)))
				return;

			bool appliedNow = false;
			if (!SystemServices::Keyboard::set(layout, variant, &appliedNow))
				window->displayNotificationMessage(_U("\uF071  ") + _("UNABLE TO CHANGE THE KEYBOARD LAYOUT"));
			else if (!appliedNow)
				s->setVariable("reboot", true); });
	}
}
