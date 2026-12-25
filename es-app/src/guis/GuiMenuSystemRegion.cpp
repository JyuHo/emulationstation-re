#include "guis/GuiMenuInternal.h"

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

	if (EsLocale::isRTL())
	{
		language_choice->add("العربية", "ar_YE", language == "ar_YE");
	}
	else
	{
		// force rtl processing
		language_choice->add(Font::processRTLText("العربية"), "ar_YE", language == "ar_YE");
	}
	language_choice->add("CATALÀ", "ca_ES", language == "ca_ES");
	language_choice->add("ČEŠTINA", "cs_CZ", language == "cs_CZ");
	language_choice->add("CYMRAEG", "cy_GB", language == "cy_GB");
	language_choice->add("DEUTSCH", "de_DE", language == "de_DE");
	language_choice->add("ΕΛΛΗΝΙΚΆ", "el_GR", language == "el_GR");
	language_choice->add("ENGLISH (US)", "en_US", language == "en_US" || language == "en");
	language_choice->add("ENGLISH (UK)", "en_GB", language == "en_GB");
	language_choice->add("ESPAÑOL", "es_ES", language == "es_ES" || language == "es");
	language_choice->add("ESPAÑOL MEXICANO", "es_MX", language == "es_MX");
	language_choice->add("EUSKARA", "eu_ES", language == "eu_ES");
	language_choice->add("SUOMI", "fi_FI", language == "fi_FI");
	language_choice->add("FRANÇAIS", "fr_FR", language == "fr_FR" || language == "fr");
	language_choice->add("GALEGO", "gl_ES", language == "gl_ES");
	language_choice->add(Font::processRTLText("עברית"), "he_IL", language == "he_IL");
	language_choice->add("MAGYAR", "hu_HU", language == "hu_HU");
	language_choice->add("BAHASA INDONESIA", "id_ID", language == "id_ID");
	language_choice->add("ITALIANO", "it_IT", language == "it_IT");
	language_choice->add("日本語", "ja_JP", language == "ja_JP");
	language_choice->add("한국어", "ko_KR", language == "ko_KR" || language == "ko");
	language_choice->add("NORSK BOKMÅL", "nb_NO", language == "nb_NO");
	language_choice->add("NEDERLANDS", "nl_NL", language == "nl_NL");
	language_choice->add("NORSK NYNORSK", "nn_NO", language == "nn_NO");
	language_choice->add("OCCITAN", "oc_FR", language == "oc_FR");
	language_choice->add("POLSKI", "pl_PL", language == "pl_PL");
	language_choice->add("PORTUGUÊS BRASILEIRO", "pt_BR", language == "pt_BR");
	language_choice->add("PORTUGUÊS", "pt_PT", language == "pt_PT");
	language_choice->add("ROMÂNĂ", "ro_RO", language == "ro_RO");
	language_choice->add("РУССКИЙ", "ru_RU", language == "ru_RU");
	language_choice->add("SLOVENČINA", "sk_SK", language == "sk_SK");
	language_choice->add("SVENSKA", "sv_SE", language == "sv_SE");
	language_choice->add("TÜRKÇE", "tr_TR", language == "tr_TR");
	language_choice->add("УКРАЇНСЬКА", "uk_UA", language == "uk_UA");
	language_choice->add("TIẾNG VIỆT", "vi_VN", language == "vi_VN");
	language_choice->add("简体中文", "zh_CN", language == "zh_CN");
	language_choice->add("正體中文", "zh_TW", language == "zh_TW");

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
