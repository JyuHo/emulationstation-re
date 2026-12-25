#include "ThemeTree.h"

#include "anim/ThemeStoryboard.h"
#include "es_rust_theme.h"
#include "utils/RustTexts.h"

using Utils::RustText::text;

namespace
{
	void addName(void* names, EsText name, EsText displayName) noexcept
	{
		static_cast<std::vector<std::pair<std::string, std::string>>*>(names)->emplace_back(text(name), text(displayName));
	}

	void addSubset(void* subsets, const EsThemeChoice* choice) noexcept
	{
		auto& subset = static_cast<std::vector<Subset>*>(subsets)->emplace_back(text(choice->subset), text(choice->name), text(choice->displayName), text(choice->subsetDisplayName));
		subset.appliesTo = Utils::RustText::texts(choice->appliesTo);
	}
}   // namespace

bool ThemeTree::readView(const EsTheme* theme, const std::string& name, ThemeView& view)
{
	ThemeTree tree(view);
	const EsThemeVisitor visitor{ &tree, setView, openElement, addProperty, addStoryboard, closeElement };
	return es_theme_visit(theme, Utils::RustText::view(name), &visitor);
}

std::vector<std::pair<std::string, std::string>> ThemeTree::readViewNames(const EsTheme* theme)
{
	std::vector<std::pair<std::string, std::string>> names;
	es_theme_views(theme, &names, addName);
	return names;
}

std::vector<Subset> ThemeTree::readSubsets(const EsTheme* theme)
{
	std::vector<Subset> subsets;
	es_theme_choices(theme, &subsets, addSubset);
	return subsets;
}

void ThemeTree::setView(void* tree, const EsThemeView* view) noexcept
{
	ThemeView& target = static_cast<ThemeTree*>(tree)->mView;
	target.displayName = text(view->displayName);
	target.baseType = text(view->baseType);
	target.extraTransition = text(view->extraTransition);
	target.extraTransitionDirection = text(view->extraTransitionDirection);
	target.extraTransitionSpeed = view->extraTransitionSpeed;
	target.isCustomView = view->isCustom;
	target.orderedKeys = Utils::RustText::texts(view->orderedKeys);
}

void ThemeTree::openElement(void* tree, EsText name, EsText type, int32_t extra) noexcept
{
	auto* self = static_cast<ThemeTree*>(tree);
	ThemeElement* element = nullptr;
	if (self->mElements.empty())
		element = &self->mView.elements[text(name)];
	else
		element = &self->mElements.back()->children.emplace_back(text(name), ThemeElement()).second;

	element->type = text(type);
	element->extra = extra;
	self->mElements.push_back(element);
}

void ThemeTree::addProperty(void* tree, EsText name, const EsThemeValue* value) noexcept
{
	static_cast<ThemeTree*>(tree)->mElements.back()->properties.emplace(text(name), ThemeElement::Property(*value));
}

void ThemeTree::addStoryboard(void* tree, const EsThemeStoryboard* storyboard) noexcept
{
	static_cast<ThemeTree*>(tree)->mElements.back()->mStoryBoards[text(storyboard->event)] = new ThemeStoryboard(*storyboard);
}

void ThemeTree::closeElement(void* tree) noexcept
{
	static_cast<ThemeTree*>(tree)->mElements.pop_back();
}
