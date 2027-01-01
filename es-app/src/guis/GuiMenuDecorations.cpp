#include "guis/GuiMenuInternal.h"

#include "Settings.h"
#include "es_rust_ui_final_guards.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

// Decoration set discovery and its option list.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

void GuiMenuPages::addDecorationSetOptionListComponent(Window* window, GuiSettings* parentWindow, const std::vector<DecorationSetInfo>& sets, const std::string& configName)
{
	auto decorations = std::make_shared<OptionListComponent<std::string>>(window, _("DECORATION SET"), false);
	decorations->setRowTemplate([window, sets](const std::string& data, ComponentListRow& row)
	    { createDecorationItemTemplate(window, sets, data, row); });

	const std::string autoLabel = _("AUTO");
	const std::string noneLabel = _("NONE");
	std::vector<std::string> items = { autoLabel, noneLabel };
	for (const auto& set : sets)
		items.push_back(set.name);

	const std::string bezel = SystemConf::getInstance()->get(configName + ".bezel");
	for (const auto& item : items)
	{
		const bool isSelected = es_decoration_selected(Utils::RustText::view(bezel), Utils::RustText::view(item), Utils::RustText::view(autoLabel), Utils::RustText::view(noneLabel));
		decorations->add(item, item, isSelected);
	}

	if (!decorations->hasSelection())
		decorations->selectFirstItem();

	parentWindow->addWithLabel(_("DECORATION SET"), decorations);
	parentWindow->addSaveFunc([decorations, configName, autoLabel, noneLabel]
	    {
		const std::string selected = decorations->getSelected();
		const EsText saved = es_decoration_saved(Utils::RustText::view(selected), Utils::RustText::view(autoLabel), Utils::RustText::view(noneLabel));
		SystemConf::getInstance()->set(configName + ".bezel", Utils::RustText::text(saved)); });
}

void GuiMenuPages::createDecorationItemTemplate(Window* window, const std::vector<DecorationSetInfo>& sets, const std::string& data, ComponentListRow& row)
{
	Vector2f maxSize(Renderer::getScreenWidth() * 0.14, Renderer::getScreenHeight() * 0.14);

	int IMGPADDING = Renderer::getScreenHeight() * 0.01f;

	const auto& theme = ThemeData::getMenuTheme();
	std::shared_ptr<Font> font = theme->Text.font;
	unsigned int color = theme->Text.color;

	// spacer between icon and text
	auto spacer = std::make_shared<GuiComponent>(window);
	spacer->setSize(IMGPADDING, 0);
	row.addElement(spacer, false);

	const std::string autoLabel = _("AUTO");
	const std::string noneLabel = _("NONE");
	std::string label;
	es_decoration_label(Utils::RustText::view(data), Utils::RustText::view(autoLabel), Utils::RustText::view(noneLabel), &label, Utils::RustText::append);

	row.addElement(std::make_shared<TextComponent>(window, label, font, color, ALIGN_LEFT), true);

	std::string imageUrl;

	for (const auto& set : sets)
		if (set.name == data)
			imageUrl = set.imageUrl;

	// image
	if (!imageUrl.empty())
	{
		spacer->setSize(IMGPADDING, maxSize.y());
		auto icon = std::make_shared<ImageComponent>(window);
		icon->setImage(imageUrl, false, maxSize);
		icon->setMaxSize(maxSize);
		icon->setColorShift(theme->Text.color);
		icon->setPadding(IMGPADDING);
		row.addElement(icon, false);
	}
}

std::vector<DecorationSetInfo> GuiMenu::getDecorationsSets(SystemData* system)
{
	std::vector<DecorationSetInfo> sets;
	if (system == nullptr)
		return sets;

	std::vector<std::string> paths = {
		Paths::getUserDecorationsPath(),
		Paths::getDecorationsPath()
	};
	const auto pathViews = Utils::RustText::views(paths);
	es_decoration_sets({ pathViews.data(), pathViews.size() }, Utils::RustText::view(system->getName()), Settings::UseFileCache(), &sets,
	    [](void* out, EsText name, EsText path, EsText image)
	    { static_cast<std::vector<DecorationSetInfo>*>(out)->emplace_back(Utils::RustText::text(name), Utils::RustText::text(path), Utils::RustText::text(image)); });

	// sort and remove duplicates; the user's set keeps its place before a system one with the same name
	std::vector<std::string> names;
	names.reserve(sets.size());
	for (const auto& set : sets)
		names.push_back(set.name);
	const auto nameViews = Utils::RustText::views(names);
	std::vector<size_t> order;
	es_decoration_order({ nameViews.data(), nameViews.size() }, &order, [](void* out, size_t place)
	    { static_cast<std::vector<size_t>*>(out)->push_back(place); });
	std::vector<DecorationSetInfo> sorted;
	sorted.reserve(order.size());
	for (const size_t place : order)
		sorted.push_back(sets[place]);
	return sorted;
}
