#include "ThemeData.h"

#include "GuiComponent.h"
#include "es_rust_theme_shader.h"
#include "utils/RustText.h"

#include <map>
#include <string>
#include <vector>

namespace
{
	void addShaderParameter(void* parameters, EsText name, EsText value)
	{
		(*static_cast<std::map<std::string, std::string>*>(parameters))[Utils::RustText::text(name)] = Utils::RustText::text(value);
	}
}   // namespace

bool ThemeData::parseCustomShader(const ThemeData::ThemeElement* elem, Renderer::ShaderInfo* pShader, const std::string& type)
{
	if (pShader == nullptr)
		return false;

	pShader->path = "";
	pShader->parameters.clear();
	if (elem == nullptr)
		return false;

	std::vector<EsThemeShaderProperty> properties;
	std::vector<EsThemeShaderChild> children;
	children.reserve(elem->children.size());
	for (const auto& child : elem->children)
	{
		children.push_back({ Utils::RustText::view(child.second.type), properties.size(), 0 });
		for (const auto& prop : child.second.properties)
			properties.push_back({ Utils::RustText::view(prop.first), static_cast<uint8_t>(prop.second.type), Utils::RustText::view(prop.second.s) });
		children.back().propertyCount = properties.size() - children.back().firstProperty;
	}

	const EsThemeShaderInput input{ children.data(), children.size(), properties.data(), properties.size() };
	std::string path;
	es_theme_shader_parse(&input, Utils::RustText::view(type), &path, Utils::RustText::append, &pShader->parameters, addShaderParameter);
	pShader->path = path;
	return !pShader->path.empty();
}

void ThemeData::applySelfTheme(GuiComponent* comp, const ThemeElement& elem)
{
	auto theme = std::make_shared<ThemeData>(true);

	ThemeView& view = theme->mViews["default"];
	view.elements.insert(std::pair<std::string, ThemeElement>("default", elem));

	comp->applyTheme(theme, "default", "default", ThemeFlags::ALL);
}
