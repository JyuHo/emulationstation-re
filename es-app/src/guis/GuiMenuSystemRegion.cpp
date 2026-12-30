#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "utils/RustText.h"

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
		auto split = [](const std::string& entry)
		{ auto tab = entry.find('\t'); return std::make_pair(entry.substr(0, tab), entry.substr(tab + 1)); };

		bool layoutFound = false;
		for (const auto& entry : SystemServices::Keyboard::layouts())
		{
			auto [code, label] = split(entry);
			layoutFound |= code == curLayout;
			keyboard_layout->add(label, code, code == curLayout);
		}
		if (!layoutFound)
			keyboard_layout->add(curLayout, curLayout, true);

		// "" is the layout without variant
		auto populateVariants = [keyboard_variant, split](const std::string& layout, const std::string& selected)
		{
			auto variants = SystemServices::Keyboard::variants(layout);
			bool found = std::any_of(variants.cbegin(), variants.cend(), [&](const std::string& entry)
			    { return split(entry).first == selected; });

			keyboard_variant->clear();
			keyboard_variant->add(_("NONE"), "", !found);
			for (const auto& entry : variants)
			{
				auto [code, label] = split(entry);
				keyboard_variant->add(label, code, found && code == selected);
			}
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
			if (layout == curLayout && variant == curVariant)
				return;

			bool appliedNow = false;
			if (!SystemServices::Keyboard::set(layout, variant, &appliedNow))
				window->displayNotificationMessage(_U("\uF071  ") + _("UNABLE TO CHANGE THE KEYBOARD LAYOUT"));
			else if (!appliedNow)
				s->setVariable("reboot", true); });
	}
}
