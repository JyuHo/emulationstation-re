// Compares the menu theme, subset and custom shader rules in Rust with the C++ code they replaced:
// ThemeDataMenuLoad.cpp, ThemeDataMenu.cpp, ThemeDataSubset.cpp and ThemeDataShader.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_theme_menu.h"
#include "es_rust_theme_shader.h"
#include "es_rust_theme_set.h"
#include "es_rust_theme_subset.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20270102);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 20)
			std::printf("FAILED %s\n", what.c_str());
	}

	EsText asText(const std::string& value)
	{
		return { reinterpret_cast<const uint8_t*>(value.data()), value.size() };
	}

	std::string text(EsText value)
	{
		if (value.length == 0)
			return "";
		return std::string(reinterpret_cast<const char*>(value.data), value.length);
	}

	void append(void* out, const uint8_t* data, size_t length)
	{
		static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length);
	}

	std::string randomBytes(int maxLength)
	{
		static const unsigned char BYTES[] = { 0, 1, ' ', '-', '.', '/', 'A', 'a', 'e', 'g', 'i', 'm', 't', 'x', '\n', 0x80, 0xFF };
		const int length = below(maxLength + 1);
		std::string value;
		for (int i = 0; i < length; ++i)
			value.push_back(static_cast<char>(BYTES[below(static_cast<int>(sizeof(BYTES)))]));
		return value;
	}

	bool sameFloat(float a, float b)
	{
		return std::memcmp(&a, &b, sizeof(float)) == 0;
	}

	// -----------------------------------------------------------------------------
	// Synthetic theme element model shared by the old reference and the new FFI calls.
	// -----------------------------------------------------------------------------

	struct Model;

	struct OldProperty
	{
		uint8_t type = 0;   // ThemeElement::Property::PropertyType: 0 is String
		std::string s;
		uint32_t i = 0;
		float f = 0.0f;
		bool b = false;
		float x = 0.0f;
		float y = 0.0f;
	};

	struct OldElement
	{
		std::string type;
		int id = 0;
		Model* model = nullptr;
		std::vector<std::pair<std::string, OldProperty>> properties;
		std::vector<std::pair<std::string, OldElement>> children;

		const OldProperty* findProperty(const std::string& name) const
		{
			for (const auto& [key, property] : properties)
				if (key == name)
					return &property;
			return nullptr;
		}

		// ThemeElement::has, ThemeElement::get<...>. The menu reference calls they are the same
		// calls as the old C++ code made, so the traces can be compared.
		bool has(const std::string& name) const;
		const std::string& getString(const std::string& name) const;
		uint32_t getColor(const std::string& name) const;
		float getFloat(const std::string& name) const;
		bool getBool(const std::string& name) const;
		std::pair<float, float> getCorner(const std::string& name) const;
		const std::vector<std::pair<std::string, OldProperty>>& propertiesOf() const;

		bool hasRaw(const std::string& name) const
		{
			return findProperty(name) != nullptr;
		}

		const std::string& getStringRaw(const std::string& name) const
		{
			static const std::string EMPTY;
			const OldProperty* property = findProperty(name);
			return property == nullptr ? EMPTY : property->s;
		}
	};

	struct ShaderData
	{
		std::string path;
		std::map<std::string, std::string> parameters;
	};

	std::string oldReplace(const std::string& value, const std::string& what, const std::string& with)
	{
		std::string result;
		size_t start = 0;
		while (true)
		{
			const size_t found = value.find(what, start);
			if (found == std::string::npos)
				break;
			result.append(value, start, found - start);
			result += with;
			start = found + what.size();
		}
		result.append(value, start, std::string::npos);
		return result;
	}

	// ThemeData::parseCustomShader, copied from ThemeDataShader.cpp before the port.
	bool oldParseCustomShader(const OldElement* elem, ShaderData& shader, const std::string& type)
	{
		shader.path = "";
		shader.parameters.clear();

		for (const auto& child : elem->children)
		{
			if (child.second.type == type && child.second.hasRaw("path"))
			{
				const std::string path = child.second.getStringRaw("path");
				if (!path.empty())
				{
					shader.path = path;

					for (const auto& prop : child.second.properties)
					{
						if (prop.first == "pos" || prop.first == "path" || prop.first == "size" || prop.first == "zIndex")
							continue;

						if (prop.second.type != 0)
							continue;

						shader.parameters[prop.first] = prop.second.s;

						if (prop.first != "enabled_binding" && prop.first.find("_binding") != std::string::npos)
							shader.parameters[oldReplace(prop.first, "_binding", "")] = "";
					}
				}
			}
		}

		return !shader.path.empty();
	}

	static const int STYLE_LARGE = 0;
	static const int STYLE_SMALL = 1;
	static const int STYLE_MEDIUM = 2;

	struct Model
	{
		std::map<std::string, std::map<std::string, OldElement>> views;
		std::set<std::string> resources;
		std::string language;
		std::vector<std::string> log;
		size_t nextFont = 0;
		int nextId = 1;

		void reset()
		{
			log.clear();
			nextFont = 0;
		}

		OldElement& addElement(const std::string& view, const std::string& name, const std::string& type)
		{
			OldElement& element = views[view][name];
			element.model = this;
			element.type = type;
			element.id = nextId++;
			return element;
		}

		OldElement* getElement(const std::string& view, const std::string& name, const std::string& expectedType)
		{
			log.push_back("element:" + view + "." + name + ":" + expectedType);
			auto viewIt = views.find(view);
			if (viewIt == views.cend())
				return nullptr;
			auto elemIt = viewIt->second.find(name);
			if (elemIt == viewIt->second.cend())
				return nullptr;
			if (!expectedType.empty() && elemIt->second.type != expectedType)
				return nullptr;
			return &elemIt->second;
		}

		bool fileExists(const std::string& path)
		{
			log.push_back("exists:" + path);
			return resources.count(path) != 0;
		}

		size_t makeFont(const OldElement& element, int style)
		{
			log.push_back("font:" + std::to_string(element.id) + ":" + std::to_string(style));
			return nextFont++;
		}

		ShaderData parseShader(const OldElement& element, const std::string& type)
		{
			log.push_back("shader:" + std::to_string(element.id) + ":" + type);
			ShaderData result;
			oldParseCustomShader(&element, result, type);
			return result;
		}
	};

	bool OldElement::has(const std::string& name) const
	{
		model->log.push_back("has:" + std::to_string(id) + ":" + name);
		return findProperty(name) != nullptr;
	}

	const std::string& OldElement::getString(const std::string& name) const
	{
		model->log.push_back("getString:" + std::to_string(id) + ":" + name);
		static const std::string EMPTY;
		const OldProperty* property = findProperty(name);
		return property == nullptr ? EMPTY : property->s;
	}

	uint32_t OldElement::getColor(const std::string& name) const
	{
		model->log.push_back("getColor:" + std::to_string(id) + ":" + name);
		const OldProperty* property = findProperty(name);
		return property == nullptr ? 0 : property->i;
	}

	float OldElement::getFloat(const std::string& name) const
	{
		model->log.push_back("getFloat:" + std::to_string(id) + ":" + name);
		const OldProperty* property = findProperty(name);
		return property == nullptr ? 0.0f : property->f;
	}

	bool OldElement::getBool(const std::string& name) const
	{
		model->log.push_back("getBool:" + std::to_string(id) + ":" + name);
		const OldProperty* property = findProperty(name);
		return property == nullptr ? false : property->b;
	}

	std::pair<float, float> OldElement::getCorner(const std::string& name) const
	{
		model->log.push_back("getCorner:" + std::to_string(id) + ":" + name);
		const OldProperty* property = findProperty(name);
		return property == nullptr ? std::pair<float, float>{ 0.0f, 0.0f } : std::pair<float, float>{ property->x, property->y };
	}

	const std::vector<std::pair<std::string, OldProperty>>& OldElement::propertiesOf() const
	{
		model->log.push_back("properties:" + std::to_string(id));
		return properties;
	}

	OldProperty stringProperty(const std::string& value)
	{
		OldProperty property;
		property.type = 0;
		property.s = value;
		return property;
	}

	OldProperty colorProperty(uint32_t value)
	{
		OldProperty property;
		property.type = 1;
		property.i = value;
		return property;
	}

	OldProperty floatProperty(float value)
	{
		OldProperty property;
		property.type = 2;
		property.f = value;
		return property;
	}

	OldProperty boolProperty(bool value)
	{
		OldProperty property;
		property.type = 3;
		property.b = value;
		return property;
	}

	OldProperty cornerProperty(float x, float y)
	{
		OldProperty property;
		property.type = 4;
		property.x = x;
		property.y = y;
		return property;
	}

	void addProperty(OldElement& element, const std::string& name, const OldProperty& property)
	{
		element.properties.emplace_back(name, property);
	}

	// -----------------------------------------------------------------------------
	// Old menu placement, copied from ThemeDataMenuLoad.cpp and ThemeDataMenu.cpp.
	// -----------------------------------------------------------------------------

	struct ShaderState
	{
		std::string path;
		std::map<std::string, std::string> parameters;
	};

	struct MenuState
	{
		static const size_t DEFAULT_FONT = 5000;

		struct Background
		{
			uint32_t color = 0xFFFFFFFF;
			uint32_t centerColor = 0xFFFFFFFF;
			std::string path = ":/frame.png";
			std::string fadePath = ":/scroll_gradient.png";
			float cornerWidth = 16.0f;
			float cornerHeight = 16.0f;
			uint32_t scrollbarColor = 0;
			float scrollbarSize = 0.0025f;
			float scrollbarCorner = 0.01f;
			std::string scrollbarAlignment = "innerright";
			ShaderState fadeShader;
			ShaderState menuShader;
		};

		struct Element
		{
			uint32_t color = 0;
			uint32_t selectedColor = 0;
			uint32_t selectorColor = 0;
			uint32_t separatorColor = 0;
			uint32_t selectorGradientColor = 0;
			bool selectorGradientType = true;
			std::string path;
			size_t font = 0;
		};

		struct Group
		{
			uint32_t color = 0x777777FF;
			uint32_t backgroundColor = 0x00000010;
			uint32_t separatorColor = 0xC6C7C6FF;
			float lineSpacing = 2.0f;
			std::string path;
			size_t font = DEFAULT_FONT + 4;
			int alignment = 0;
			bool visible = false;
		};

		struct Icons
		{
			std::string on = ":/on.svg";
			std::string off = ":/off.svg";
			std::string onoffauto = ":/auto.svg";
			std::string option_arrow = ":/option_arrow.svg";
			std::string arrow = ":/arrow.svg";
			std::string knob = ":/slider_knob.svg";
			std::string textinput_ninepatch = ":/textinput_ninepatch.png";
			std::string textinput_ninepatch_active = ":/textinput_ninepatch_active.png";
		};

		struct Button
		{
			std::string path = ":/button.png";
			std::string filledPath = ":/button_filled.png";
			float cornerWidth = 16.0f;
			float cornerHeight = 16.0f;
		};

		struct Grid
		{
			bool hasSeparatorColor = false;
			uint32_t separatorColor = 0xC6C7C6FF;
		};

		Background background;
		Element title{ 0x555555FF, 0x555555FF, 0x555555FF, 0xFFFFFFFF, 0x555555FF, true, "", DEFAULT_FONT };
		Element text{ 0x777777FF, 0xFFFFFFFF, 0x878787FF, 0xC6C7C6FF, 0x878787FF, true, "", DEFAULT_FONT + 2 };
		Element textSmall{ 0x777777FF, 0xFFFFFFFF, 0x878787FF, 0xC6C7C6FF, 0x878787FF, true, "", DEFAULT_FONT + 3 };
		Element footer{ 0xC6C6C6FF, 0xC6C6C6FF, 0xC6C6C6FF, 0xFFFFFFFF, 0xC6C6C6FF, true, "", DEFAULT_FONT + 1 };
		Group group;
		Icons icons;
		Button button;
		Grid grid;
		std::map<std::string, std::string> menuIcons;
	};

	void oldLoadMenuTheme(Model& model, MenuState& menu)
	{
		OldElement* elem = model.getElement("menu", "menubg", "menuBackground");
		if (elem)
		{
			if (elem->has("path") && model.fileExists(elem->getString("path")))
				menu.background.path = elem->getString("path");

			if (elem->has("fadePath") && model.fileExists(elem->getString("fadePath")))
				menu.background.fadePath = elem->getString("fadePath");

			if (elem->has("color"))
			{
				menu.background.color = elem->getColor("color");
				menu.background.centerColor = menu.background.color;
			}

			if (elem->has("centerColor"))
			{
				menu.background.centerColor = elem->getColor("centerColor");
				if (!elem->has("color"))
					menu.background.color = menu.background.centerColor;
			}

			if (elem->has("cornerSize"))
			{
				const auto corner = elem->getCorner("cornerSize");
				menu.background.cornerWidth = corner.first;
				menu.background.cornerHeight = corner.second;
			}

			if (elem->has("scrollbarColor"))
				menu.background.scrollbarColor = elem->getColor("scrollbarColor");

			if (elem->has("scrollbarSize"))
				menu.background.scrollbarSize = elem->getFloat("scrollbarSize");

			if (elem->has("scrollbarCorner"))
				menu.background.scrollbarCorner = elem->getFloat("scrollbarCorner");

			if (elem->has("scrollbarAlignment"))
				menu.background.scrollbarAlignment = elem->getString("scrollbarAlignment");

			const ShaderData fadeShader = model.parseShader(*elem, "fadeShader");
			menu.background.fadeShader.path = fadeShader.path;
			menu.background.fadeShader.parameters = fadeShader.parameters;
			const ShaderData menuShader = model.parseShader(*elem, "menuShader");
			menu.background.menuShader.path = menuShader.path;
			menu.background.menuShader.parameters = menuShader.parameters;
		}

		elem = model.getElement("menu", "menutitle", "menuText");
		if (elem)
		{
			if (elem->has("fontPath") || elem->has("fontSize"))
				menu.title.font = model.makeFont(*elem, STYLE_LARGE);
			if (elem->has("color"))
				menu.title.color = elem->getColor("color");
			if (elem->has("selectorColor"))
				menu.title.selectorColor = elem->getColor("selectorColor");
		}

		elem = model.getElement("menu", "menufooter", "menuText");
		if (elem)
		{
			if (elem->has("fontPath") || elem->has("fontSize"))
				menu.footer.font = model.makeFont(*elem, STYLE_SMALL);
			if (elem->has("color"))
				menu.footer.color = elem->getColor("color");
			if (elem->has("selectorColor"))
				menu.footer.selectorColor = elem->getColor("selectorColor");
		}

		elem = model.getElement("menu", "menugrid", "menuGrid");
		if (elem)
		{
			if (elem->has("separatorColor"))
			{
				menu.grid.hasSeparatorColor = true;
				menu.grid.separatorColor = elem->getColor("separatorColor");
			}
		}

		elem = model.getElement("menu", "menutextsmall", "menuTextSmall");
		if (elem)
		{
			menu.group.visible = true;

			if (elem->has("fontPath") || elem->has("fontSize"))
			{
				const size_t font = model.makeFont(*elem, STYLE_SMALL);
				menu.textSmall.font = font;
				menu.group.font = font;
			}

			if (elem->has("color"))
			{
				menu.textSmall.color = elem->getColor("color");
				menu.group.color = menu.textSmall.color;
			}

			if (elem->has("selectedColor"))
				menu.text.selectedColor = elem->getColor("selectedColor");
			if (elem->has("selectorColor"))
				menu.text.selectedColor = elem->getColor("selectorColor");
		}

		elem = model.getElement("menu", "menutext", "menuText");
		if (elem)
		{
			if (elem->has("fontPath") || elem->has("fontSize"))
				menu.text.font = model.makeFont(*elem, STYLE_MEDIUM);

			if (elem->has("color"))
				menu.text.color = elem->getColor("color");
			if (elem->has("separatorColor"))
			{
				menu.text.separatorColor = elem->getColor("separatorColor");
				menu.group.separatorColor = menu.text.separatorColor;
			}
			if (elem->has("selectedColor"))
				menu.text.selectedColor = elem->getColor("selectedColor");
			if (elem->has("selectorColor"))
			{
				menu.text.selectorColor = elem->getColor("selectorColor");
				menu.text.selectorGradientColor = menu.text.selectorColor;
			}
			if (elem->has("selectorColorEnd"))
				menu.text.selectorGradientColor = elem->getColor("selectorColorEnd");
			if (elem->has("selectorGradientType"))
				menu.text.selectorGradientType = elem->getString("selectorGradientType").compare("horizontal") != 0;
		}

		elem = model.getElement("menu", "menugroup", "menuGroup");
		if (elem)
		{
			menu.group.visible = true;

			if (elem->has("fontPath") || elem->has("fontSize"))
				menu.group.font = model.makeFont(*elem, STYLE_SMALL);
			if (elem->has("color"))
				menu.group.color = elem->getColor("color");
			if (elem->has("backgroundColor"))
				menu.group.backgroundColor = elem->getColor("backgroundColor");
			if (elem->has("separatorColor"))
				menu.group.separatorColor = elem->getColor("separatorColor");
			if (elem->has("lineSpacing"))
				menu.group.lineSpacing = elem->getFloat("lineSpacing");
			if (elem->has("visible"))
				menu.group.visible = elem->getBool("visible");

			if (elem->has("alignment"))
			{
				const std::string str = elem->getString("alignment");
				if (str == "left")
					menu.group.alignment = 0;
				else if (str == "center")
					menu.group.alignment = 1;
				else if (str == "right")
					menu.group.alignment = 2;
			}
		}

		elem = model.getElement("menu", "menubutton", "menuButton");
		if (elem)
		{
			if (elem->has("path"))
				menu.button.path = elem->getString("path");
			if (elem->has("filledPath"))
				menu.button.filledPath = elem->getString("filledPath");
			if (elem->has("cornerSize"))
			{
				const auto corner = elem->getCorner("cornerSize");
				menu.button.cornerWidth = corner.first;
				menu.button.cornerHeight = corner.second;
			}
		}

		elem = model.getElement("menu", "menutextedit", "menuTextEdit");
		if (elem)
		{
			if (elem->has("active") && model.fileExists(elem->getString("active")))
				menu.icons.textinput_ninepatch_active = elem->getString("active");
			if (elem->has("inactive") && model.fileExists(elem->getString("inactive")))
				menu.icons.textinput_ninepatch = elem->getString("inactive");
		}

		elem = model.getElement("menu", "menuswitch", "menuSwitch");
		if (elem)
		{
			if (elem->has("pathOn") && model.fileExists(elem->getString("pathOn")))
				menu.icons.on = elem->getString("pathOn");
			if (elem->has("pathOff") && model.fileExists(elem->getString("pathOff")))
				menu.icons.off = elem->getString("pathOff");
		}

		elem = model.getElement("menu", "menuslider", "menuSlider");
		if (elem && elem->has("path") && model.fileExists(elem->getString("path")))
			menu.icons.knob = elem->getString("path");
	}

	void oldMenuTheme(Model& model, MenuState& menu)
	{
		oldLoadMenuTheme(model, menu);

		OldElement* elem = model.getElement("menu", "menuicons", "menuIcons");
		if (elem)
		{
			for (const auto& prop : elem->propertiesOf())
			{
				const std::string path = prop.second.s;
				if (!path.empty() && model.fileExists(path))
					menu.menuIcons[prop.first] = path;
			}
		}

		const std::string auto_lang = ":/auto_" + model.language + ".svg";
		if (model.fileExists(auto_lang))
			menu.icons.onoffauto = auto_lang;
	}

	// -----------------------------------------------------------------------------
	// New FFI harness.
	// -----------------------------------------------------------------------------

	struct NewContext
	{
		Model* model = nullptr;
		std::array<std::string, static_cast<size_t>(ES_THEME_MENU_TEXT_COUNT)> texts;
		std::vector<std::pair<std::string, std::string>> icons;
		std::array<std::map<std::string, std::string>, 2> shaderParameters;
	};

	const void* newElement(void* context, EsText view, EsText name, EsText expectedType)
	{
		return static_cast<NewContext*>(context)->model->getElement(text(view), text(name), text(expectedType));
	}

	bool newHas(void* context, const void* element, EsText name)
	{
		return static_cast<const OldElement*>(element)->has(text(name));
	}

	EsText newString(void* context, const void* element, EsText name)
	{
		return asText(static_cast<const OldElement*>(element)->getString(text(name)));
	}

	uint32_t newColor(void* context, const void* element, EsText name)
	{
		return static_cast<const OldElement*>(element)->getColor(text(name));
	}

	float newNumber(void* context, const void* element, EsText name)
	{
		return static_cast<const OldElement*>(element)->getFloat(text(name));
	}

	bool newBoolean(void* context, const void* element, EsText name)
	{
		return static_cast<const OldElement*>(element)->getBool(text(name));
	}

	EsThemeVector2 newCorner(void* context, const void* element, EsText name)
	{
		const auto corner = static_cast<const OldElement*>(element)->getCorner(text(name));
		return { corner.first, corner.second };
	}

	void newProperties(void* context, const void* element, void* out, void (*add)(void* out, EsText name, EsText text))
	{
		const auto& properties = static_cast<const OldElement*>(element)->propertiesOf();
		for (const auto& [name, property] : properties)
			add(out, asText(name), asText(property.s));
	}

	bool newExists(void* context, EsText path)
	{
		return static_cast<NewContext*>(context)->model->fileExists(text(path));
	}

	size_t newFont(void* context, const void* element, EsThemeMenuFont font)
	{
		return static_cast<NewContext*>(context)->model->makeFont(*static_cast<const OldElement*>(element), static_cast<int>(font));
	}

	void newParseShader(void* context, const void* element, EsText type, void* pathOut, EsAppend appendPath, void* parametersOut, void (*addParameter)(void* parametersOut, EsText name, EsText value))
	{
		const auto* oldElement = static_cast<const OldElement*>(element);
		const ShaderData shader = static_cast<NewContext*>(context)->model->parseShader(*oldElement, text(type));
		appendPath(pathOut, reinterpret_cast<const uint8_t*>(shader.path.data()), shader.path.size());
		for (const auto& [name, value] : shader.parameters)
			addParameter(parametersOut, asText(name), asText(value));
	}

	void newSetText(void* context, EsThemeMenuText field, EsText value)
	{
		static_cast<NewContext*>(context)->texts[field] = text(value);
	}

	void newAddIcon(void* context, EsText name, EsText path)
	{
		static_cast<NewContext*>(context)->icons.emplace_back(text(name), text(path));
	}

	void newAddShaderParameter(void* context, uint8_t shader, EsText name, EsText value)
	{
		static_cast<NewContext*>(context)->shaderParameters[shader][text(name)] = text(value);
	}

	void applyNewUpdate(const EsThemeMenuUpdate& update, const NewContext& context, MenuState& menu)
	{
		const auto& texts = context.texts;
		MenuState::Background& background = menu.background;
		if (update.background.setPath)
			background.path = texts[ES_THEME_MENU_TEXT_BACKGROUND_PATH];
		if (update.background.setFadePath)
			background.fadePath = texts[ES_THEME_MENU_TEXT_BACKGROUND_FADE_PATH];
		if (update.background.setColor)
			background.color = update.background.color;
		if (update.background.setCenterColor)
			background.centerColor = update.background.centerColor;
		if (update.background.setCornerSize)
		{
			background.cornerWidth = update.background.cornerWidth;
			background.cornerHeight = update.background.cornerHeight;
		}
		if (update.background.setScrollbarColor)
			background.scrollbarColor = update.background.scrollbarColor;
		if (update.background.setScrollbarSize)
			background.scrollbarSize = update.background.scrollbarSize;
		if (update.background.setScrollbarCorner)
			background.scrollbarCorner = update.background.scrollbarCorner;
		if (update.background.setScrollbarAlignment)
			background.scrollbarAlignment = texts[ES_THEME_MENU_TEXT_BACKGROUND_SCROLLBAR_ALIGNMENT];
		if (update.background.setFadeShader)
		{
			background.fadeShader.path = texts[ES_THEME_MENU_TEXT_BACKGROUND_FADE_SHADER_PATH];
			background.fadeShader.parameters = context.shaderParameters[0];
		}
		if (update.background.setMenuShader)
		{
			background.menuShader.path = texts[ES_THEME_MENU_TEXT_BACKGROUND_MENU_SHADER_PATH];
			background.menuShader.parameters = context.shaderParameters[1];
		}

		const auto applyElementFields = [&context](const EsThemeMenuElementUpdate& from, MenuState::Element& to)
		{
			if (from.setFont)
				to.font = from.font;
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
		applyElementFields(update.title, menu.title);
		applyElementFields(update.footer, menu.footer);
		applyElementFields(update.text, menu.text);
		applyElementFields(update.textSmall, menu.textSmall);

		if (update.setGridSeparatorColor)
		{
			menu.grid.hasSeparatorColor = true;
			menu.grid.separatorColor = update.gridSeparatorColor;
		}
		if (update.group.setFont)
			menu.group.font = update.group.font;
		if (update.group.setColor)
			menu.group.color = update.group.color;
		if (update.group.setBackgroundColor)
			menu.group.backgroundColor = update.group.backgroundColor;
		if (update.group.setSeparatorColor)
			menu.group.separatorColor = update.group.separatorColor;
		if (update.group.setLineSpacing)
			menu.group.lineSpacing = update.group.lineSpacing;
		if (update.group.setVisible)
			menu.group.visible = update.group.visible;
		if (update.group.setAlignment)
			menu.group.alignment = update.group.alignment;
		if (update.button.setPath)
			menu.button.path = texts[ES_THEME_MENU_TEXT_BUTTON_PATH];
		if (update.button.setFilledPath)
			menu.button.filledPath = texts[ES_THEME_MENU_TEXT_BUTTON_FILLED_PATH];
		if (update.button.setCornerSize)
		{
			menu.button.cornerWidth = update.button.cornerWidth;
			menu.button.cornerHeight = update.button.cornerHeight;
		}
		if (update.icons.setOn)
			menu.icons.on = texts[ES_THEME_MENU_TEXT_ICON_ON];
		if (update.icons.setOff)
			menu.icons.off = texts[ES_THEME_MENU_TEXT_ICON_OFF];
		if (update.icons.setKnob)
			menu.icons.knob = texts[ES_THEME_MENU_TEXT_ICON_KNOB];
		if (update.icons.setTextInput)
			menu.icons.textinput_ninepatch = texts[ES_THEME_MENU_TEXT_ICON_TEXTINPUT];
		if (update.icons.setTextInputActive)
			menu.icons.textinput_ninepatch_active = texts[ES_THEME_MENU_TEXT_ICON_TEXTINPUT_ACTIVE];
		if (update.icons.setOnOffAuto)
			menu.icons.onoffauto = texts[ES_THEME_MENU_TEXT_ICON_ONOFFAUTO];
		for (const auto& [name, path] : context.icons)
			menu.menuIcons[name] = path;
	}

	MenuState newMenuTheme(Model& model, std::vector<std::string>& trace)
	{
		NewContext context;
		context.model = &model;
		const EsThemeMenuHost host{ &context, newElement, newHas, newString, newColor, newNumber, newBoolean, newCorner, newProperties, newExists, newFont, newParseShader };
		const EsThemeMenuOutput output{ &context, newSetText, newAddIcon, newAddShaderParameter };
		const EsThemeMenuUpdate update = es_theme_menu_load(&host, asText(model.language), &output);
		trace = model.log;
		MenuState menu;
		applyNewUpdate(update, context, menu);
		return menu;
	}

	bool sameShader(const ShaderState& a, const ShaderState& b)
	{
		return a.path == b.path && a.parameters == b.parameters;
	}

	bool sameElement(const MenuState::Element& a, const MenuState::Element& b)
	{
		return a.color == b.color && a.selectedColor == b.selectedColor && a.selectorColor == b.selectorColor && a.separatorColor == b.separatorColor && a.selectorGradientColor == b.selectorGradientColor && a.selectorGradientType == b.selectorGradientType && a.path == b.path && a.font == b.font;
	}

	bool sameMenu(const MenuState& a, const MenuState& b)
	{
		const auto& ab = a.background;
		const auto& bb = b.background;
		return ab.color == bb.color && ab.centerColor == bb.centerColor && ab.path == bb.path && ab.fadePath == bb.fadePath && sameFloat(ab.cornerWidth, bb.cornerWidth) && sameFloat(ab.cornerHeight, bb.cornerHeight) && ab.scrollbarColor == bb.scrollbarColor && sameFloat(ab.scrollbarSize, bb.scrollbarSize) && sameFloat(ab.scrollbarCorner, bb.scrollbarCorner) && ab.scrollbarAlignment == bb.scrollbarAlignment && sameShader(ab.fadeShader, bb.fadeShader) && sameShader(ab.menuShader, bb.menuShader) && sameElement(a.title, b.title) && sameElement(a.text, b.text) && sameElement(a.textSmall, b.textSmall) && sameElement(a.footer, b.footer) && a.group.color == b.group.color && a.group.backgroundColor == b.group.backgroundColor && a.group.separatorColor == b.group.separatorColor && sameFloat(a.group.lineSpacing, b.group.lineSpacing) && a.group.path == b.group.path && a.group.font == b.group.font && a.group.alignment == b.group.alignment && a.group.visible == b.group.visible && a.icons.on == b.icons.on && a.icons.off == b.icons.off && a.icons.onoffauto == b.icons.onoffauto && a.icons.option_arrow == b.icons.option_arrow && a.icons.arrow == b.icons.arrow && a.icons.knob == b.icons.knob && a.icons.textinput_ninepatch == b.icons.textinput_ninepatch && a.icons.textinput_ninepatch_active == b.icons.textinput_ninepatch_active && a.button.path == b.button.path && a.button.filledPath == b.button.filledPath && sameFloat(a.button.cornerWidth, b.button.cornerWidth) && sameFloat(a.button.cornerHeight, b.button.cornerHeight) && a.grid.hasSeparatorColor == b.grid.hasSeparatorColor && a.grid.separatorColor == b.grid.separatorColor && a.menuIcons == b.menuIcons;
	}

	void checkMenuModel(Model& model, const std::string& what)
	{
		model.reset();
		MenuState expected;
		oldMenuTheme(model, expected);
		const std::vector<std::string> expectedTrace = model.log;

		model.reset();
		std::vector<std::string> gotTrace;
		const MenuState got = newMenuTheme(model, gotTrace);

		check(sameMenu(expected, got), what + " state");
		check(gotTrace == expectedTrace, what + " calls");
	}

	// -----------------------------------------------------------------------------
	// Menu test cases.
	// -----------------------------------------------------------------------------

	std::string randomPath(Model& model)
	{
		if (!model.resources.empty() && below(2) == 0)
		{
			auto it = model.resources.cbegin();
			std::advance(it, below(static_cast<int>(model.resources.size())));
			return *it;
		}
		return randomBytes(10);
	}

	void addRandomString(OldElement& element, Model& model, const std::string& name)
	{
		addProperty(element, name, stringProperty(below(4) == 0 ? "" : randomPath(model)));
	}

	void testMenuEdgeCases()
	{
		{
			Model model;
			model.language = "en";
			checkMenuModel(model, "empty theme");
		}

		{
			Model model;
			model.language = std::string("fr\0x", 4);
			const std::string autoLang = std::string(":/auto_") + model.language + ".svg";
			model.resources = { "exists.png", std::string("a\0b", 3), autoLang, ":path", "fade.glsl", "menu.glsl", "e1", "e2", "e3", "e4", "e5", "e6", "e7", "e8" };

			OldElement& bg = model.addElement("menu", "menubg", "menuBackground");
			addProperty(bg, "path", stringProperty("exists.png"));
			addProperty(bg, "fadePath", stringProperty("missing.png"));
			addProperty(bg, "color", colorProperty(0x12345678));
			addProperty(bg, "centerColor", colorProperty(0x9ABCDEF0));
			addProperty(bg, "cornerSize", cornerProperty(3.5f, 7.25f));
			addProperty(bg, "scrollbarColor", colorProperty(0xDEADBEEF));
			addProperty(bg, "scrollbarSize", floatProperty(-0.125f));
			addProperty(bg, "scrollbarCorner", floatProperty(4.5f));
			addProperty(bg, "scrollbarAlignment", stringProperty(std::string("a\0b", 3)));

			OldElement fade;
			fade.type = "fadeShader";
			addProperty(fade, "path", stringProperty("fade.glsl"));
			addProperty(fade, "strength", stringProperty("0.5"));
			addProperty(fade, "amount", floatProperty(1.0f));
			addProperty(fade, "pos", stringProperty("1 2"));
			addProperty(fade, "color_binding", stringProperty("x"));
			addProperty(fade, "color", stringProperty("red"));
			addProperty(fade, "enabled_binding", stringProperty("true"));
			bg.children.emplace_back("fade", fade);

			OldElement menuShader;
			menuShader.type = "menuShader";
			addProperty(menuShader, "path", stringProperty("menu.glsl"));
			addProperty(menuShader, "other_binding", stringProperty("value"));
			bg.children.emplace_back("menu", menuShader);

			OldElement& title = model.addElement("menu", "menutitle", "menuText");
			addProperty(title, "fontPath", stringProperty("font.ttf"));
			addProperty(title, "fontSize", floatProperty(20.0f));
			addProperty(title, "color", colorProperty(0x11111111));
			addProperty(title, "selectorColor", colorProperty(0x22222222));

			OldElement& footer = model.addElement("menu", "menufooter", "menuText");
			addProperty(footer, "fontSize", floatProperty(10.0f));
			addProperty(footer, "color", colorProperty(0x33333333));
			addProperty(footer, "selectorColor", colorProperty(0x44444444));

			OldElement& grid = model.addElement("menu", "menugrid", "menuGrid");
			addProperty(grid, "separatorColor", colorProperty(0x55555555));

			OldElement& small = model.addElement("menu", "menutextsmall", "menuTextSmall");
			addProperty(small, "fontPath", stringProperty("small.ttf"));
			addProperty(small, "color", colorProperty(0x66666666));
			addProperty(small, "selectedColor", colorProperty(0x77777777));
			addProperty(small, "selectorColor", colorProperty(0x88888888));

			OldElement& textElem = model.addElement("menu", "menutext", "menuText");
			addProperty(textElem, "fontSize", floatProperty(12.0f));
			addProperty(textElem, "color", colorProperty(0x99999999));
			addProperty(textElem, "separatorColor", colorProperty(0xAAAAAAAA));
			addProperty(textElem, "selectedColor", colorProperty(0xBBBBBBBB));
			addProperty(textElem, "selectorColor", colorProperty(0xCCCCCCCC));
			addProperty(textElem, "selectorColorEnd", colorProperty(0xDDDDDDDD));
			addProperty(textElem, "selectorGradientType", stringProperty("horizontal"));

			OldElement& group = model.addElement("menu", "menugroup", "menuGroup");
			addProperty(group, "fontPath", stringProperty("group.ttf"));
			addProperty(group, "color", colorProperty(0x10101010));
			addProperty(group, "backgroundColor", colorProperty(0x20202020));
			addProperty(group, "separatorColor", colorProperty(0x30303030));
			addProperty(group, "lineSpacing", floatProperty(1.75f));
			addProperty(group, "visible", boolProperty(true));
			addProperty(group, "alignment", stringProperty("right"));

			OldElement& button = model.addElement("menu", "menubutton", "menuButton");
			addProperty(button, "path", stringProperty("button.png"));
			addProperty(button, "filledPath", stringProperty(""));
			addProperty(button, "cornerSize", cornerProperty(2.0f, 4.0f));

			OldElement& edit = model.addElement("menu", "menutextedit", "menuTextEdit");
			addProperty(edit, "active", stringProperty("e1"));
			addProperty(edit, "inactive", stringProperty("nope"));

			OldElement& sw = model.addElement("menu", "menuswitch", "menuSwitch");
			addProperty(sw, "pathOn", stringProperty("e2"));
			addProperty(sw, "pathOff", stringProperty("e3"));

			OldElement& slider = model.addElement("menu", "menuslider", "menuSlider");
			addProperty(slider, "path", stringProperty("e4"));

			OldElement& icons = model.addElement("menu", "menuicons", "menuIcons");
			addProperty(icons, "empty", stringProperty(""));
			addProperty(icons, "one", stringProperty("e5"));
			addProperty(icons, "missing", stringProperty("gone"));
			addProperty(icons, "odd\0key", stringProperty(std::string("a\0b", 3)));
			addProperty(icons, std::string("key\0with", 8), stringProperty("e6"));
			addProperty(icons, "nonstring", colorProperty(0x1234));

			checkMenuModel(model, "full theme");
		}

		// Wrong element type is not read at all.
		{
			Model model;
			model.language = "en";
			OldElement& bg = model.addElement("menu", "menubg", "wrongType");
			addProperty(bg, "path", stringProperty("x"));
			checkMenuModel(model, "wrong element type");
		}

		// Background colors and paths: all combinations of color/centerColor and path checks.
		for (int mask = 0; mask < 16; ++mask)
		{
			Model model;
			model.language = "en";
			model.resources = { "present" };
			OldElement& bg = model.addElement("menu", "menubg", "menuBackground");
			if (mask & 1)
				addProperty(bg, "color", colorProperty(0xA1A2A3A4));
			if (mask & 2)
				addProperty(bg, "centerColor", colorProperty(0xB1B2B3B4));
			if (mask & 4)
				addProperty(bg, "path", stringProperty("present"));
			if (mask & 8)
				addProperty(bg, "fadePath", stringProperty("present"));
			checkMenuModel(model, "background colors " + std::to_string(mask));
		}

		// Text small and text selected/selector overwrite order.
		for (int mask = 0; mask < 32; ++mask)
		{
			Model model;
			model.language = "en";
			OldElement& small = model.addElement("menu", "menutextsmall", "menuTextSmall");
			if (mask & 1)
				addProperty(small, "selectedColor", colorProperty(1));
			if (mask & 2)
				addProperty(small, "selectorColor", colorProperty(2));
			OldElement& textElem = model.addElement("menu", "menutext", "menuText");
			if (mask & 4)
				addProperty(textElem, "selectedColor", colorProperty(3));
			if (mask & 8)
				addProperty(textElem, "selectorColor", colorProperty(4));
			if (mask & 16)
				addProperty(textElem, "selectorColorEnd", colorProperty(5));
			checkMenuModel(model, "text colors " + std::to_string(mask));
		}

		// Font variants, group visibility and alignment.
		{
			const char* const ALIGNMENTS[] = { "", "left", "center", "right", "LEFT", "center\0", "other" };
			for (const char* alignment : ALIGNMENTS)
			{
				Model model;
				model.language = "en";
				for (const char* name : { "menutitle", "menufooter", "menutextsmall", "menutext", "menugroup" })
				{
					const bool group = std::string(name) == "menugroup";
					OldElement& elem = model.addElement("menu", name, group ? "menuGroup" : std::string(name) == "menutextsmall" ? "menuTextSmall"
					                                                                                                             : "menuText");
					if (below(2) == 0)
						addProperty(elem, "fontPath", stringProperty("f"));
					else
						addProperty(elem, "fontSize", floatProperty(10.0f));
					if (group)
						addProperty(elem, "alignment", stringProperty(alignment));
				}
				checkMenuModel(model, std::string("alignment ") + alignment);
			}
			for (int smallExists = 0; smallExists < 2; ++smallExists)
			{
				for (int hasVisible = 0; hasVisible < 2; ++hasVisible)
				{
					for (int visible = 0; visible < 2; ++visible)
					{
						Model model;
						model.language = "en";
						if (smallExists)
							model.addElement("menu", "menutextsmall", "menuTextSmall");
						OldElement& group = model.addElement("menu", "menugroup", "menuGroup");
						if (hasVisible)
							addProperty(group, "visible", boolProperty(visible != 0));
						checkMenuModel(model, "group visibility");
					}
				}
			}
		}

		// Icons and menu icons: present, absent, empty, missing and present resources.
		for (int mask = 0; mask < 16; ++mask)
		{
			Model model;
			model.language = "en";
			model.resources = { "yes", "e" };
			OldElement& edit = model.addElement("menu", "menutextedit", "menuTextEdit");
			if (mask & 1)
				addProperty(edit, "active", stringProperty("yes"));
			if (mask & 2)
				addProperty(edit, "inactive", stringProperty(""));
			OldElement& sw = model.addElement("menu", "menuswitch", "menuSwitch");
			if (mask & 4)
				addProperty(sw, "pathOn", stringProperty("no"));
			if (mask & 8)
				addProperty(sw, "pathOff", stringProperty("e"));
			OldElement& slider = model.addElement("menu", "menuslider", "menuSlider");
			addProperty(slider, "path", stringProperty("yes"));
			OldElement& icons = model.addElement("menu", "menuicons", "menuIcons");
			addProperty(icons, "a", stringProperty("yes"));
			addProperty(icons, "b", stringProperty(""));
			addProperty(icons, "c", stringProperty("no"));
			checkMenuModel(model, "icons " + std::to_string(mask));
		}
	}

	void testMenuRandom()
	{
		static const char* const ELEMENT_NAMES[] = { "menubg", "menutitle", "menufooter", "menugrid", "menutextsmall", "menutext", "menugroup", "menubutton", "menutextedit", "menuswitch", "menuslider", "menuicons" };
		static const char* const ELEMENT_TYPES[] = { "menuBackground", "menuText", "menuText", "menuGrid", "menuTextSmall", "menuText", "menuGroup", "menuButton", "menuTextEdit", "menuSwitch", "menuSlider", "menuIcons" };
		static const char* const PROPERTIES[] = {
			"path", "fadePath", "color", "centerColor", "cornerSize", "scrollbarColor", "scrollbarSize", "scrollbarCorner", "scrollbarAlignment",
			"fontPath", "fontSize", "selectorColor", "separatorColor", "selectedColor", "selectorColorEnd", "selectorGradientType",
			"backgroundColor", "lineSpacing", "visible", "alignment", "filledPath", "active", "inactive", "pathOn", "pathOff"
		};

		for (int round = 0; round < 250; ++round)
		{
			Model model;
			model.language = below(4) == 0 ? "" : randomBytes(6);
			const std::string autoLang = ":/auto_" + model.language + ".svg";
			if (below(2) == 0)
				model.resources.insert(autoLang);
			for (int i = 0; i < 8; ++i)
				model.resources.insert(randomBytes(8));

			for (int index = 0; index < 12; ++index)
			{
				if (below(3) == 0)
					continue;
				const std::string name = ELEMENT_NAMES[index];
				std::string type = ELEMENT_TYPES[index];
				if (below(10) == 0)
					type = "wrong";
				OldElement& elem = model.addElement("menu", name, type);

				if (index == 0)
				{
					// menuBackground has shader children.
					const int childCount = below(3);
					for (int c = 0; c < childCount; ++c)
					{
						OldElement child;
						child.type = below(2) == 0 ? "fadeShader" : "menuShader";
						const int propertyCount = below(5);
						for (int p = 0; p < propertyCount; ++p)
						{
							static const char* const SHADER_PROPERTIES[] = { "path", "pos", "size", "zIndex", "strength", "color_binding", "enabled_binding", "x", "x_binding" };
							const std::string propName = below(5) == 0 ? randomBytes(8) : SHADER_PROPERTIES[below(static_cast<int>(std::size(SHADER_PROPERTIES)))];
							OldProperty property;
							property.type = below(2) == 0 ? 0 : static_cast<uint8_t>(below(5));
							property.s = below(3) == 0 ? randomPath(model) : randomBytes(8);
							addProperty(child, propName, property);
						}
						elem.children.emplace_back("shader" + std::to_string(c), child);
					}
				}

				if (index == 11)
				{
					const int propertyCount = below(8);
					for (int p = 0; p < propertyCount; ++p)
					{
						const std::string key = below(3) == 0 ? randomBytes(6) : "icon" + std::to_string(below(5));
						const std::string value = below(4) == 0 ? "" : randomPath(model);
						addProperty(elem, key, stringProperty(value));
					}
					continue;
				}

				static const char* const FIRST_PROPERTIES[] = {
					"path", "fontPath", "fontSize", "separatorColor", "fontPath", "fontPath", "fontPath", "path", "active", "pathOn", "path"
				};
				const int propertyCount = below(12);
				for (int p = 0; p < propertyCount; ++p)
				{
					const std::string propertyName = below(3) == 0 ? std::string(FIRST_PROPERTIES[index]) : PROPERTIES[below(static_cast<int>(std::size(PROPERTIES)))];
					if (propertyName == "cornerSize")
						addProperty(elem, propertyName, cornerProperty(static_cast<float>(below(20)) / 2.0f, static_cast<float>(below(20)) / 4.0f));
					else if (propertyName == "color" || propertyName == "centerColor" || propertyName == "scrollbarColor" || propertyName == "selectorColor" || propertyName == "separatorColor" || propertyName == "selectedColor" || propertyName == "selectorColorEnd" || propertyName == "backgroundColor")
						addProperty(elem, propertyName, colorProperty(static_cast<uint32_t>(generator())));
					else if (propertyName == "scrollbarSize" || propertyName == "scrollbarCorner" || propertyName == "lineSpacing" || propertyName == "fontSize")
						addProperty(elem, propertyName, floatProperty(static_cast<float>(below(200)) / 8.0f - 10.0f));
					else if (propertyName == "visible")
						addProperty(elem, propertyName, boolProperty(below(2) != 0));
					else if (propertyName == "alignment")
					{
						static const char* const VALUES[] = { "left", "center", "right", "other", "" };
						addProperty(elem, propertyName, stringProperty(below(5) == 0 ? randomBytes(5) : std::string(VALUES[below(5)])));
					}
					else if (propertyName == "selectorGradientType")
					{
						static const char* const VALUES[] = { "horizontal", "vertical", "other", "" };
						addProperty(elem, propertyName, stringProperty(below(3) == 0 ? randomBytes(5) : std::string(VALUES[below(4)])));
					}
					else if (propertyName == "fontPath")
						addProperty(elem, propertyName, stringProperty(randomPath(model)));
					else if (propertyName == "path" || propertyName == "fadePath" || propertyName == "filledPath" || propertyName == "active" || propertyName == "inactive" || propertyName == "pathOn" || propertyName == "pathOff")
						addProperty(elem, propertyName, stringProperty(below(4) == 0 ? "" : randomPath(model)));
					else
						addProperty(elem, propertyName, below(2) == 0 ? floatProperty(1.0f) : stringProperty(randomBytes(6)));
				}
			}
			checkMenuModel(model, "random menu " + std::to_string(round));
		}
	}

	// -----------------------------------------------------------------------------
	// Shader tests.
	// -----------------------------------------------------------------------------

	void testShaderFixed()
	{
		{
			OldElement root;
			ShaderData oldShader;
			check(!oldParseCustomShader(&root, oldShader, "shader"), "empty element has no shader");
			OldElement emptyChild;
			root.children.emplace_back("child", emptyChild);
			check(!oldParseCustomShader(&root, oldShader, "shader"), "child without path");
		}

		{
			OldElement root;
			OldElement child;
			child.type = "shader";
			addProperty(child, "path", stringProperty("first.glsl"));
			addProperty(child, "strength", stringProperty("0.5"));
			addProperty(child, "pos", stringProperty("1 2"));
			addProperty(child, "size", stringProperty("3 4"));
			addProperty(child, "zIndex", stringProperty("5"));
			addProperty(child, "count", floatProperty(1.0f));
			addProperty(child, "color_binding", stringProperty("x"));
			addProperty(child, "color", stringProperty("red"));
			addProperty(child, "enabled_binding", stringProperty("true"));
			root.children.emplace_back("one", child);

			OldElement second;
			second.type = "shader";
			addProperty(second, "path", stringProperty(""));
			addProperty(second, "ignored", stringProperty("x"));
			root.children.emplace_back("empty", second);

			OldElement other;
			other.type = "other";
			addProperty(other, "path", stringProperty("other.glsl"));
			root.children.emplace_back("other", other);

			OldElement third;
			third.type = "shader";
			addProperty(third, "path", stringProperty("last.glsl"));
			addProperty(third, "strength", stringProperty("1.0"));
			root.children.emplace_back("three", third);

			ShaderData oldShader;
			const bool oldFound = oldParseCustomShader(&root, oldShader, "shader");

			std::vector<EsThemeShaderChild> children;
			std::vector<EsThemeShaderProperty> properties;
			for (const auto& [name, element] : root.children)
			{
				children.push_back({ asText(element.type), properties.size(), 0 });
				for (const auto& [propName, property] : element.properties)
					properties.push_back({ asText(propName), property.type, asText(property.s) });
				children.back().propertyCount = properties.size() - children.back().firstProperty;
			}
			EsThemeShaderInput input{ children.data(), children.size(), properties.data(), properties.size() };
			std::string gotPath;
			std::map<std::string, std::string> gotParameters;
			const bool gotFound = es_theme_shader_parse(&input, asText("shader"), &gotPath, append, &gotParameters,
			    [](void* out, EsText name, EsText value)
			    { (*static_cast<std::map<std::string, std::string>*>(out))[text(name)] = text(value); });

			check(gotFound == oldFound, "shader found");
			check(gotPath == oldShader.path, "shader path");
			check(gotParameters == oldShader.parameters, "shader parameters");
			check(gotPath == "last.glsl", "shader keeps the last path");
			check(gotParameters["strength"] == "1.0", "shader keeps the last strength");
			check(gotParameters["color"] == "red", "shader keeps color from the first child");
			check(gotParameters[""] == "", "binding adds the stripped parameter");
			check(gotParameters["enabled_binding"] == "true", "enabled_binding is kept");
		}
	}

	void testShaderRandom()
	{
		static const char* const TYPES[] = { "shader", "other", "", "shader\0x" };
		static const char* const NAMES[] = { "path", "pos", "size", "zIndex", "enabled_binding", "color_binding", "color", "x", "x_binding", "_binding", "name\0odd" };
		for (int round = 0; round < 250; ++round)
		{
			OldElement root;
			const int childCount = below(6);
			for (int c = 0; c < childCount; ++c)
			{
				OldElement child;
				child.type = below(4) == 0 ? randomBytes(8) : std::string(TYPES[below(static_cast<int>(std::size(TYPES)))]);
				const int propertyCount = below(7);
				for (int p = 0; p < propertyCount; ++p)
				{
					const std::string name = below(4) == 0 ? randomBytes(8) : std::string(NAMES[below(static_cast<int>(std::size(NAMES)))]);
					OldProperty property;
					property.type = below(3) == 0 ? 0 : static_cast<uint8_t>(below(7));
					property.s = below(4) == 0 ? randomBytes(8) : randomBytes(8);
					addProperty(child, name, property);
				}
				root.children.emplace_back("c" + std::to_string(c), child);
			}
			const std::string type = below(4) == 0 ? randomBytes(8) : std::string(TYPES[below(static_cast<int>(std::size(TYPES)))]);

			ShaderData oldShader;
			const bool oldFound = oldParseCustomShader(&root, oldShader, type);

			std::vector<EsThemeShaderChild> children;
			std::vector<EsThemeShaderProperty> properties;
			for (const auto& [name, element] : root.children)
			{
				children.push_back({ asText(element.type), properties.size(), 0 });
				for (const auto& [propName, property] : element.properties)
					properties.push_back({ asText(propName), property.type, asText(property.s) });
				children.back().propertyCount = properties.size() - children.back().firstProperty;
			}
			EsThemeShaderInput input{ children.data(), children.size(), properties.data(), properties.size() };
			std::string gotPath;
			std::map<std::string, std::string> gotParameters;
			const bool gotFound = es_theme_shader_parse(&input, asText(type), &gotPath, append, &gotParameters,
			    [](void* out, EsText name, EsText value)
			    { (*static_cast<std::map<std::string, std::string>*>(out))[text(name)] = text(value); });

			check(gotFound == oldFound, "random shader found " + std::to_string(round));
			check(gotPath == oldShader.path, "random shader path " + std::to_string(round));
			check(gotParameters == oldShader.parameters, "random shader parameters " + std::to_string(round));
		}
	}

	// -----------------------------------------------------------------------------
	// Subset tests.
	// -----------------------------------------------------------------------------

	struct OldSubset
	{
		std::string subset;
		std::string name;
		std::string displayName;
		std::string subSetDisplayName;
		std::vector<std::string> appliesTo;
	};

	bool sameSubset(const OldSubset& a, const OldSubset& b)
	{
		return a.subset == b.subset && a.name == b.name && a.displayName == b.displayName && a.subSetDisplayName == b.subSetDisplayName && a.appliesTo == b.appliesTo;
	}

	// ThemeDataSubset.cpp reference functions, copied before the port.
	std::vector<std::pair<std::string, std::string>> oldViewsOfTheme(const std::vector<std::pair<std::string, std::string>>& names)
	{
		std::vector<std::pair<std::string, std::string>> ret;
		for (const auto& [name, displayName] : names)
			if (name != "menu" && name != "system" && name != "screen" && name != "splash")
				ret.emplace_back(name, displayName.empty() ? name : displayName);
		return ret;
	}

	std::vector<OldSubset> oldGetSubSet(const std::vector<OldSubset>& subsets, const std::string& subset)
	{
		std::vector<OldSubset> ret;
		for (const auto& it : subsets)
			if (it.subset == subset)
				ret.push_back(it);
		return ret;
	}

	std::vector<std::string> oldGetSubSetNames(const std::vector<OldSubset>& subsets, const std::string ofView)
	{
		std::vector<std::string> ret;
		for (const auto& it : subsets)
		{
			if (std::find(ret.cbegin(), ret.cend(), it.subset) == ret.cend())
			{
				if (ofView.empty())
					ret.push_back(it.subset);
				else if (std::find(it.appliesTo.cbegin(), it.appliesTo.cend(), ofView) != it.appliesTo.cend())
					ret.push_back(it.subset);
			}
		}
		return ret;
	}

	std::string oldGetDefaultSubSetValue(const std::vector<OldSubset>& subsets, const std::string subsetname)
	{
		for (const auto& it : subsets)
			if (it.subset == subsetname)
				return it.name;
		return "";
	}

	struct SubsetInputs
	{
		std::vector<EsText> appliesTo;
		std::vector<EsThemeSubsetInput> items;

		explicit SubsetInputs(const std::vector<OldSubset>& subsets)
		{
			size_t total = 0;
			for (const auto& subset : subsets)
				total += subset.appliesTo.size();
			appliesTo.reserve(total);
			items.reserve(subsets.size());
			for (const auto& subset : subsets)
			{
				const size_t first = appliesTo.size();
				for (const auto& view : subset.appliesTo)
					appliesTo.push_back(asText(view));
				const EsTexts views{ subset.appliesTo.empty() ? nullptr : appliesTo.data() + first, subset.appliesTo.size() };
				items.push_back({ asText(subset.subset), asText(subset.name), views });
			}
		}

		EsThemeSubsets list() const
		{
			return { items.data(), items.size() };
		}
	};

	void checkSubsets(const std::vector<OldSubset>& subsets, const std::vector<std::string>& views, const std::string& what)
	{
		const std::vector<OldSubset> expectedMatches = oldGetSubSet(subsets, views.empty() ? std::string("colors") : views[0]);
		const SubsetInputs inputs(subsets);

		std::vector<size_t> places;
		es_theme_subset_matches(inputs.list(), asText(views.empty() ? std::string("colors") : views[0]), &places, [](void* out, size_t place)
		    { static_cast<std::vector<size_t>*>(out)->push_back(place); });
		std::vector<OldSubset> gotMatches;
		for (const size_t place : places)
			gotMatches.push_back(subsets[place]);
		check(gotMatches.size() == expectedMatches.size() && std::equal(gotMatches.cbegin(), gotMatches.cend(), expectedMatches.cbegin(), sameSubset), what + " matches");

		for (const std::string& view : views)
		{
			const std::vector<std::string> expectedNames = oldGetSubSetNames(subsets, view);
			std::vector<std::string> gotNames;
			es_theme_subset_names(inputs.list(), asText(view), &gotNames, [](void* out, EsText name)
			    { static_cast<std::vector<std::string>*>(out)->push_back(text(name)); });
			check(gotNames == expectedNames, what + " names of " + view);

			const std::string expectedDefault = oldGetDefaultSubSetValue(subsets, view);
			std::string gotDefault;
			es_theme_subset_default_value(inputs.list(), asText(view), &gotDefault, append);
			check(gotDefault == expectedDefault, what + " default of " + view);
		}
	}

	void testSubsets()
	{
		{
			const std::vector<std::pair<std::string, std::string>> names = {
				{ "menu", "Menu" },
				{ "basic", "" },
				{ "system", "System" },
				{ "screen", "" },
				{ "splash", "Splash" },
				{ "custom", "My View" },
				{ std::string("odd\0name", 8), "" },
				{ std::string("shown\0x", 7), std::string("a\0b", 3) },
				{ "MENU", "" },
			};
			const auto expected = oldViewsOfTheme(names);
			std::vector<EsThemeViewName> input;
			for (const auto& [name, displayName] : names)
				input.push_back({ asText(name), asText(displayName) });
			std::vector<std::pair<std::string, std::string>> got;
			es_theme_views_of_theme({ input.data(), input.size() }, &got, [](void* out, EsText name, EsText display)
			    { static_cast<std::vector<std::pair<std::string, std::string>>*>(out)->emplace_back(text(name), text(display)); });
			check(got == expected, "views of theme");
		}

		const std::vector<OldSubset> subsets = {
			{ "colors", "dark", "Dark", "Colours", {} },
			{ "colors", "light", "Light", "Colours", { "basic" } },
			{ "icons", "full", "Full", "Icons", { "basic", "grid" } },
			{ "icons", "empty", "", "", {} },
			{ std::string("odd\0set", 7), std::string("v\0al", 4), "Odd", "Odd display", { std::string("odd\0view", 8) } },
			{ "colors", "blue", "", "", { "basic" } },
			{ "", "empty-name", "Empty", "Empty", {} },
		};
		checkSubsets(subsets, { "", "basic", "grid", "missing", std::string("odd\0view", 8), "colors" }, "fixed subsets");
		checkSubsets({}, { "", "basic" }, "no subsets");

		for (int round = 0; round < 300; ++round)
		{
			std::vector<OldSubset> randomSubsets;
			const int count = below(8);
			for (int i = 0; i < count; ++i)
			{
				OldSubset subset;
				const int pick = below(5);
				subset.subset = pick == 0 ? randomBytes(6) : (pick == 1 ? std::string("colors") : pick == 2 ? std::string("icons")
				                                                     : pick == 3                            ? std::string("")
				                                                                                            : std::string("a\0b", 3));
				subset.name = below(4) == 0 ? "" : randomBytes(6);
				subset.displayName = randomBytes(5);
				subset.subSetDisplayName = randomBytes(5);
				const int applyCount = below(4);
				for (int a = 0; a < applyCount; ++a)
				{
					static const char* const APPLY[] = { "basic", "grid", "menu", "system", "" };
					subset.appliesTo.push_back(below(3) == 0 ? randomBytes(5) : std::string(APPLY[below(static_cast<int>(std::size(APPLY)))]));
				}
				randomSubsets.push_back(subset);
			}
			std::vector<std::string> views = { "" };
			for (int v = 0; v < 5; ++v)
			{
				static const char* const VIEWS[] = { "basic", "grid", "missing", "menu", "colors" };
				views.push_back(below(3) == 0 ? randomBytes(5) : std::string(VIEWS[below(static_cast<int>(std::size(VIEWS)))]));
			}
			checkSubsets(randomSubsets, views, "random subsets " + std::to_string(round));
		}
	}

	// -----------------------------------------------------------------------------
	// Theme set tests.
	// -----------------------------------------------------------------------------

	struct OldChoice
	{
		bool found = false;
		bool changed = false;
		size_t index = 0;
	};

	// ThemeDataThemeSet.cpp selection, copied before the port.
	OldChoice oldChoose(const std::vector<std::string>& names, const std::string& selected)
	{
		if (names.empty())
			return {};
		const auto found = std::find(names.cbegin(), names.cend(), selected);
		if (found != names.cend())
			return { true, false, static_cast<size_t>(found - names.cbegin()) };
		return { true, true, 0 };
	}

	void testThemeSets()
	{
		// The old check is Utils::String::startsWith(name, ".") on the file name of the folder.
		for (int round = 0; round < 200; ++round)
		{
			std::string name = below(3) == 0 ? "." + randomBytes(6) : below(2) == 0 ? randomBytes(8)
			                                                                        : std::string(".hidden");
			const bool expectedHidden = !name.empty() && name[0] == '.';
			check(es_theme_set_hidden(asText(name)) == expectedHidden, "hidden theme set folder " + std::to_string(round));
		}
		check(es_theme_set_hidden(asText(".")), "dot folder is hidden");
		check(es_theme_set_hidden(asText(std::string(".\0x", 3))), "hidden folder with a zero");
		check(!es_theme_set_hidden(asText(std::string("\0.", 2))), "a zero before a dot is not hidden");
		check(!es_theme_set_hidden(asText("")), "empty folder is not hidden");

		for (int round = 0; round < 200; ++round)
		{
			const std::string path = below(3) == 0 ? randomBytes(10) : "/themes/main";
			const std::string system = below(3) == 0 ? randomBytes(8) : "snes";
			const std::string expected = path + "/" + system + "/theme.xml";
			std::string got;
			es_theme_set_path(asText(path), asText(system), &got, append);
			check(got == expected, "theme set path " + std::to_string(round));
		}

		std::vector<std::string> names = { "alpha", "beta", "gamma" };
		for (const std::string& selected : { std::string("alpha"), std::string("beta"), std::string("gamma"), std::string("missing"), std::string(""), std::string("Beta") })
		{
			std::vector<EsText> texts;
			for (const auto& name : names)
				texts.push_back(asText(name));
			const OldChoice expected = oldChoose(names, selected);
			const EsThemeSetChoice got = es_theme_set_choose({ texts.data(), texts.size() }, asText(selected));
			check(got.found == expected.found && got.changed == expected.changed && got.index == expected.index, "theme set choose " + selected);
		}
		{
			const EsThemeSetChoice empty = es_theme_set_choose({ nullptr, 0 }, asText("alpha"));
			check(!empty.found && !empty.changed && empty.index == 0, "theme set choose without sets");
		}

		for (int round = 0; round < 200; ++round)
		{
			std::vector<std::string> randomNames;
			const int count = below(8);
			for (int i = 0; i < count; ++i)
				randomNames.push_back((below(2) == 0 ? "set" + std::to_string(below(5)) : randomBytes(6)));
			std::sort(randomNames.begin(), randomNames.end());
			randomNames.erase(std::unique(randomNames.begin(), randomNames.end()), randomNames.end());
			std::vector<EsText> texts;
			for (const auto& name : randomNames)
				texts.push_back(asText(name));
			const std::string selected = below(2) == 0 && !randomNames.empty() ? randomNames[below(static_cast<int>(randomNames.size()))] : randomBytes(8);
			const OldChoice expected = oldChoose(randomNames, selected);
			const EsThemeSetChoice got = es_theme_set_choose({ texts.data(), texts.size() }, asText(selected));
			check(got.found == expected.found && got.changed == expected.changed && got.index == expected.index, "random theme set choose " + std::to_string(round));
		}
	}
}   // namespace

int main()
{
	testMenuEdgeCases();
	testMenuRandom();
	testShaderFixed();
	testShaderRandom();
	testSubsets();
	testThemeSets();

	if (failures == 0)
		std::printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
