#include "ThemeData.h"

#include "GuiComponent.h"
#include "utils/StringUtil.h"

bool ThemeData::parseCustomShader(const ThemeData::ThemeElement* elem, Renderer::ShaderInfo* pShader, const std::string& type)
{
	if (pShader == nullptr)
		return false;

	pShader->path = "";
	pShader->parameters.clear();

	for (const auto& child : elem->children)
	{
		if (child.second.type == type && child.second.has("path"))
		{
			auto path = child.second.get<std::string>("path");
			if (!path.empty())   // ResourceManager::getInstance()->fileExists(path))
			{
				pShader->path = path;

				for (const auto& prop : child.second.properties)
				{
					if (prop.first == "pos" || prop.first == "path" || prop.first == "size" || prop.first == "zIndex")
						continue;

					if (prop.second.type != ThemeData::ThemeElement::Property::PropertyType::String)
						continue;

					pShader->parameters[prop.first] = prop.second.s;

					if (prop.first != "enabled_binding" && prop.first.find("_binding") != std::string::npos)
						pShader->parameters[Utils::String::replace(prop.first, "_binding", "")] = "";
				}
			}
		}
	}

	return !pShader->path.empty();
}

void ThemeData::applySelfTheme(GuiComponent* comp, const ThemeElement& elem)
{
	auto theme = std::make_shared<ThemeData>(true);

	ThemeView& view = theme->mViews["default"];
	auto element = view.elements.insert(std::pair<std::string, ThemeElement>("default", elem));

	comp->applyTheme(theme, "default", "default", ThemeFlags::ALL);

	// Clear storyboard or they'll be deleted as we use a temporary fake theme...
	element.first->second.mStoryBoards.clear();
}
