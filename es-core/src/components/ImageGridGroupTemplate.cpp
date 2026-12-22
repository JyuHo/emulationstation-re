#include "components/ImageGridGroupTemplate.h"

#include "BindingManager.h"
#include "GuiComponent.h"

#include <algorithm>

namespace
{
	// {group:name} and {group:count} in the template
	class GroupBinding : public IBindable
	{
	  public:
		GroupBinding(const std::string& name, int count)
		    : mName(name), mCount(count) {}

		BindableProperty getProperty(const std::string& name) override
		{
			if (name == "name")
				return mName;
			if (name == "count")
				return mCount;
			return BindableProperty::Null;
		}

		std::string getBindableTypeName() override
		{
			return "group";
		}

	  private:
		std::string mName;
		int mCount;
	};
}   // namespace

namespace ImageGridGroupTemplate
{
	const ThemeData::ThemeElement* find(const ThemeData::ThemeElement* grid)
	{
		if (grid == nullptr)
			return nullptr;

		auto child = std::find_if(grid->children.cbegin(), grid->children.cend(), [](const std::pair<std::string, ThemeData::ThemeElement>& item)
		    { return item.first == "groupTemplate"; });

		return child != grid->children.cend() ? &child->second : nullptr;
	}

	std::shared_ptr<GuiComponent> create(Window* window, const ThemeData::ThemeElement* groupTemplate, const std::string& label, int count)
	{
		auto header = std::make_shared<GuiComponent>(window);
		header->applyStoryboard(groupTemplate);
		header->loadThemedChildren(groupTemplate);

		GroupBinding binding(label, count);
		header->updateBindings(&binding);
		return header;
	}
}   // namespace ImageGridGroupTemplate
