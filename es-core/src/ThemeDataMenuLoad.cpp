// Menu theme helper.
//
// Maps the optional menu elements and properties of a theme to the fields of
// ThemeMenu. The rules are in Rust (es-utils/src/theme_menu.rs); this file gives
// them the theme, the resources and the fonts, then assigns what changed.
#include "ThemeData.h"

#include "LocaleES.h"
#include "es_rust_theme_menu.h"
#include "resources/Font.h"
#include "resources/ResourceManager.h"
#include "utils/RustText.h"

#include <array>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{
	struct MenuLoadContext
	{
		ThemeData* theme = nullptr;
		std::vector<std::shared_ptr<Font>> fonts;
		std::array<std::string, ES_THEME_MENU_TEXT_COUNT> texts;
		std::vector<std::pair<std::string, std::string>> menuIcons;
		std::array<std::map<std::string, std::string>, 2> shaderParameters;
	};

	const ThemeElement& elementOf(const void* element)
	{
		return *static_cast<const ThemeElement*>(element);
	}

	const void* menuFindElement(void* context, EsText view, EsText name, EsText expectedType)
	{
		return static_cast<MenuLoadContext*>(context)->theme->getElement(Utils::RustText::text(view), Utils::RustText::text(name), Utils::RustText::text(expectedType));
	}

	bool menuHas(void* /*context*/, const void* element, EsText name)
	{
		return elementOf(element).has(Utils::RustText::text(name));
	}

	EsText menuString(void* /*context*/, const void* element, EsText name)
	{
		return Utils::RustText::view(elementOf(element).properties.at(Utils::RustText::text(name)).s);
	}

	uint32_t menuColor(void* /*context*/, const void* element, EsText name)
	{
		return elementOf(element).get<unsigned int>(Utils::RustText::text(name));
	}

	float menuNumber(void* /*context*/, const void* element, EsText name)
	{
		return elementOf(element).get<float>(Utils::RustText::text(name));
	}

	bool menuBoolean(void* /*context*/, const void* element, EsText name)
	{
		return elementOf(element).get<bool>(Utils::RustText::text(name));
	}

	EsThemeVector2 menuCorner(void* /*context*/, const void* element, EsText name)
	{
		const Vector2f corner = elementOf(element).get<Vector2f>(Utils::RustText::text(name));
		return { corner.x(), corner.y() };
	}

	void menuProperties(void* /*context*/, const void* element, void* out, void (*add)(void* out, EsText name, EsText value))
	{
		for (const auto& [name, property] : elementOf(element).properties)
			add(out, Utils::RustText::view(name), Utils::RustText::view(property.s));
	}

	bool menuExists(void* /*context*/, EsText path)
	{
		return ResourceManager::getInstance()->fileExists(Utils::RustText::text(path));
	}

	size_t menuFont(void* context, const void* element, EsThemeMenuFont font)
	{
		const int size = font == ES_THEME_MENU_FONT_LARGE ? FONT_SIZE_LARGE : font == ES_THEME_MENU_FONT_MEDIUM ? FONT_SIZE_MEDIUM
		                                                                                                        : FONT_SIZE_SMALL;
		auto& fonts = static_cast<MenuLoadContext*>(context)->fonts;
		fonts.push_back(Font::getFromTheme(static_cast<const ThemeElement*>(element), ThemeFlags::ALL, Font::get(size), true));
		return fonts.size() - 1;
	}

	void menuParseShader(void* /*context*/, const void* element, EsText type, void* pathOut, EsAppend appendPath, void* parametersOut, void (*addParameter)(void* parametersOut, EsText name, EsText value))
	{
		Renderer::ShaderInfo shader;
		ThemeData::parseCustomShader(static_cast<const ThemeElement*>(element), &shader, Utils::RustText::text(type));
		appendPath(pathOut, reinterpret_cast<const uint8_t*>(shader.path.data()), shader.path.size());
		for (const auto& [name, value] : shader.parameters)
			addParameter(parametersOut, Utils::RustText::view(name), Utils::RustText::view(value));
	}

	void menuSetText(void* context, EsThemeMenuText field, EsText value)
	{
		static_cast<MenuLoadContext*>(context)->texts[field] = Utils::RustText::text(value);
	}

	void menuAddIcon(void* context, EsText name, EsText path)
	{
		static_cast<MenuLoadContext*>(context)->menuIcons.emplace_back(Utils::RustText::text(name), Utils::RustText::text(path));
	}

	void menuAddShaderParameter(void* context, uint8_t shader, EsText name, EsText value)
	{
		static_cast<MenuLoadContext*>(context)->shaderParameters[shader][Utils::RustText::text(name)] = Utils::RustText::text(value);
	}
}   // namespace

void loadMenuTheme(ThemeData::ThemeMenu& menu, ThemeData* theme, std::map<std::string, std::string>& menuIcons)
{
	// The rules ask C++ for the theme elements and their properties only when the old code
	// did: existence checks are not made for absent properties and fonts are created only
	// when fontPath or fontSize is present.
	MenuLoadContext context;
	context.theme = theme;
	const EsThemeMenuHost host{ &context, menuFindElement, menuHas, menuString, menuColor, menuNumber, menuBoolean, menuCorner, menuProperties, menuExists, menuFont, menuParseShader };
	const EsThemeMenuOutput output{ &context, menuSetText, menuAddIcon, menuAddShaderParameter };
	const EsThemeMenuUpdate update = es_theme_menu_load(&host, Utils::RustText::view(EsLocale::language()), &output);
	const auto& texts = context.texts;

	// Background fields: a flag is set only when the theme gave a value. The path fields
	// were kept only when their resource exists, and the center color copied its fallback
	// into the main color when that one was absent.
	if (update.background.setPath)
		menu.Background.path = texts[ES_THEME_MENU_TEXT_BACKGROUND_PATH];
	if (update.background.setFadePath)
		menu.Background.fadePath = texts[ES_THEME_MENU_TEXT_BACKGROUND_FADE_PATH];
	if (update.background.setColor)
		menu.Background.color = update.background.color;
	if (update.background.setCenterColor)
		menu.Background.centerColor = update.background.centerColor;
	if (update.background.setCornerSize)
		menu.Background.cornerSize = Vector2f(update.background.cornerWidth, update.background.cornerHeight);
	if (update.background.setScrollbarColor)
		menu.Background.scrollbarColor = update.background.scrollbarColor;
	if (update.background.setScrollbarSize)
		menu.Background.scrollbarSize = update.background.scrollbarSize;
	if (update.background.setScrollbarCorner)
		menu.Background.scrollbarCorner = update.background.scrollbarCorner;
	if (update.background.setScrollbarAlignment)
		menu.Background.scrollbarAlignment = texts[ES_THEME_MENU_TEXT_BACKGROUND_SCROLLBAR_ALIGNMENT];
	if (update.background.setFadeShader)
	{
		menu.Background.shader.path = texts[ES_THEME_MENU_TEXT_BACKGROUND_FADE_SHADER_PATH];
		menu.Background.shader.parameters = context.shaderParameters[0];
	}
	if (update.background.setMenuShader)
	{
		menu.Background.menuShader.path = texts[ES_THEME_MENU_TEXT_BACKGROUND_MENU_SHADER_PATH];
		menu.Background.menuShader.parameters = context.shaderParameters[1];
	}

	// Title, footer and text share their update layout; the flags tell which fields changed.
	// Menutextsmall also writes the group fields and the selected color of text.
	auto applyElement = [&context](const EsThemeMenuElementUpdate& from, MenuElement& to)
	{
		if (from.setFont)
			to.font = context.fonts[from.font];
		if (from.setColor)
			to.color = from.color;
		if (from.setSelectedColor)
			to.selectedColor = from.selectedColor;
		if (from.setSelectorColor)
			to.selectorColor = from.selectorColor;
		if (from.setSeparatorColor)
			to.separatorColor = from.separatorColor;
		if (from.setSelectorGradientColor)
			to.selectorGradientColor = from.selectorGradientColor;
		if (from.setSelectorGradientType)
			to.selectorGradientType = from.selectorGradientType;
	};
	applyElement(update.title, menu.Title);
	applyElement(update.footer, menu.Footer);
	applyElement(update.text, menu.Text);
	applyElement(update.textSmall, menu.TextSmall);

	// Grid, group and button fields.
	if (update.setGridSeparatorColor)
	{
		menu.Grid.hasSeparatorColor = true;
		menu.Grid.separatorColor = update.gridSeparatorColor;
	}
	if (update.group.setFont)
		menu.Group.font = context.fonts[update.group.font];
	if (update.group.setColor)
		menu.Group.color = update.group.color;
	if (update.group.setBackgroundColor)
		menu.Group.backgroundColor = update.group.backgroundColor;
	if (update.group.setSeparatorColor)
		menu.Group.separatorColor = update.group.separatorColor;
	if (update.group.setLineSpacing)
		menu.Group.lineSpacing = update.group.lineSpacing;
	if (update.group.setVisible)
		menu.Group.visible = update.group.visible;
	if (update.group.setAlignment)
		menu.Group.alignment = update.group.alignment;
	if (update.button.setPath)
		menu.Button.path = texts[ES_THEME_MENU_TEXT_BUTTON_PATH];
	if (update.button.setFilledPath)
		menu.Button.filledPath = texts[ES_THEME_MENU_TEXT_BUTTON_FILLED_PATH];
	if (update.button.setCornerSize)
		menu.Button.cornerSize = Vector2f(update.button.cornerWidth, update.button.cornerHeight);
	// Icon paths are only set when their resource exists, except the automatic language icon
	// whose path was built and checked by the rules. Menu icons keep the property order.
	if (update.icons.setOn)
		menu.Icons.on = texts[ES_THEME_MENU_TEXT_ICON_ON];
	if (update.icons.setOff)
		menu.Icons.off = texts[ES_THEME_MENU_TEXT_ICON_OFF];
	if (update.icons.setKnob)
		menu.Icons.knob = texts[ES_THEME_MENU_TEXT_ICON_KNOB];
	if (update.icons.setTextInput)
		menu.Icons.textinput_ninepatch = texts[ES_THEME_MENU_TEXT_ICON_TEXTINPUT];
	if (update.icons.setTextInputActive)
		menu.Icons.textinput_ninepatch_active = texts[ES_THEME_MENU_TEXT_ICON_TEXTINPUT_ACTIVE];
	if (update.icons.setOnOffAuto)
		menu.Icons.onoffauto = texts[ES_THEME_MENU_TEXT_ICON_ONOFFAUTO];

	for (const auto& [name, path] : context.menuIcons)
		menuIcons[name] = path;
}
