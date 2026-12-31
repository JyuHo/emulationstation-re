// Gamelist filter editor. The screen builds a menu over a FileFilterIndex: the
// text search, the system selection of a dynamic collection, and one option
// list per filter type (genre, players, tags, ...). It has two entry points:
// the gamelist options open it for the games of one system, and the collection
// editor opens it to edit the filters of a dynamic collection. Leaving the
// menu writes the selections back to the index, saves the collection when one
// is edited, and deletes the index again when a system ends up unfiltered. The
// option lists are kept in mFilterOptions so that resetAllFilters() can clear
// them all at once, and the BACK button applies the changes.

#include "guis/GuiGamelistFilter.h"

#include "components/OptionListComponent.h"
#include "views/UIModeController.h"
#include "SystemData.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "Genres.h"
#include "es_rust_filter_menu.h"
#include "es_rust_ui_finish.h"
#include "utils/RustTexts.h"

using Utils::RustText::text;
using Utils::RustText::view;

GuiGamelistFilter::GuiGamelistFilter(Window* window, SystemData* system) : GuiComponent(window), mMenu(window, _("FILTER GAMELIST BY")), mSystem(system)
{
	mFilterIndex = mSystem->getIndex(true);
	initializeMenu();
}

GuiGamelistFilter::GuiGamelistFilter(Window* window, FileFilterIndex* filterIndex) : GuiComponent(window), mMenu(window, _("EDIT DYNAMIC COLLECTION FILTERS")), mSystem(nullptr)
{
	mFilterIndex = filterIndex;
	initializeMenu();
}

void GuiGamelistFilter::initializeMenu()
{
	addChild(&mMenu);

	if (mSystem != nullptr)
		mMenu.addEntry(_("RESET ALL FILTERS"), false, std::bind(&GuiGamelistFilter::resetAllFilters, this));
	else
	{
		addTextFilterToMenu();
		addSystemFilterToMenu();
	}

	addFiltersToMenu();

	mMenu.addButton(_("BACK"), "back", std::bind(&GuiGamelistFilter::applyFilters, this));

	if (Renderer::ScreenSettings::fullScreenMenus())
		mMenu.setPosition((Renderer::getScreenWidth() - mMenu.getSize().x()) / 2, (Renderer::getScreenHeight() - mMenu.getSize().y()) / 2);
	else
		mMenu.setPosition((Renderer::getScreenWidth() - mMenu.getSize().x()) / 2, Renderer::getScreenHeight() * 0.15f);
}

void GuiGamelistFilter::resetAllFilters()
{
	mFilterIndex->resetFilters();
	for (std::map<FilterIndexType, std::shared_ptr< OptionListComponent<std::string> >>::const_iterator it = mFilterOptions.cbegin(); it != mFilterOptions.cend(); ++it ) 
	{
		std::shared_ptr< OptionListComponent<std::string> > optionList = it->second;
		optionList->selectNone();
	}
}

GuiGamelistFilter::~GuiGamelistFilter()
{
	mFilterOptions.clear();

	if (!mFilterIndex->isFiltered() && mSystem != nullptr)
		mSystem->deleteIndex();
}

void GuiGamelistFilter::addTextFilterToMenu()
{
	auto theme = ThemeData::getMenuTheme();
	std::shared_ptr<Font> font = theme->Text.font;
	unsigned int color = theme->Text.color;

	ComponentListRow row;

	auto lbl = std::make_shared<TextComponent>(mWindow, _("FIND GAMES"), font, color);
	row.addElement(lbl, true); // label

	mTextFilter = std::make_shared<TextComponent>(mWindow, mFilterIndex->getTextFilter(), font, color, ALIGN_RIGHT);
	row.addElement(mTextFilter, true);

	auto spacer = std::make_shared<GuiComponent>(mWindow);
	spacer->setSize(Renderer::getScreenWidth() * 0.005f, 0);
	row.addElement(spacer, false);

	auto bracket = std::make_shared<ImageComponent>(mWindow);
	bracket->setImage(theme->Icons.arrow);
	bracket->setResize(Vector2f(0, lbl->getFont()->getLetterHeight()));
	row.addElement(bracket, false);

	auto updateVal = [this](const std::string& newVal) { mTextFilter->setValue(Utils::String::toUpper(newVal)); };

	row.makeAcceptInputHandler([this, updateVal]
	    {
		const EsTextEditorKind editor = es_text_editor_kind(false, false, Settings::getInstance()->getBool("UseOSK"));
		if (editor == EsTextEditorKind::OnScreenKeyboard)
			mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, _("FIND GAMES"), mTextFilter->getValue(), updateVal, false));		
		else
			mWindow->pushGui(new GuiTextEditPopup(mWindow, _("FIND GAMES"), mTextFilter->getValue(), updateVal, false)); });

	mMenu.addRow(row);
}

static std::string valueName(FilterIndexType type, const std::string& key)
{
	const EsFilterValue value = es_filter_value(type, view(key));
	const std::string name = _(text(value.name).c_str());
	return value.sign.length == 0 ? name : text(value.sign) + " " + name;
}

namespace
{
	// The genres that the games of the list have, each one under its parent
	struct GenreRows
	{
		OptionListComponent<std::string>& list;
		const std::vector<std::string>& ids;
		const FileFilterIndex& index;

		static void add(void* context, size_t place, EsText name, bool isChild)
		{
			const auto* rows = static_cast<const GenreRows*>(context);
			const std::string& id = rows->ids[place];
			rows->list.add((isChild ? "      " : "") + text(name), id, rows->index.isKeyBeingFilteredBy(id, GENRE_FILTER), false);
		}
	};
}   // namespace

static void addGenres(OptionListComponent<std::string>& list, const std::vector<std::string>& ids, const FileFilterIndex& index)
{
	std::vector<std::string> names;
	for (const auto& id : ids)
		names.push_back(Genres::genreStringFromIds({ id }));

	const auto texts = Utils::RustText::views(names);
	GenreRows rows = { list, ids, index };
	es_filter_genres({ texts.data(), texts.size() }, &rows, GenreRows::add);
}

void GuiGamelistFilter::addFiltersToMenu()
{
	const EsFilterMode mode = es_filter_mode_for(UIModeController::getInstance()->isUIModeKid(), UIModeController::getInstance()->isUIModeFull());

	for (const auto& [type, label] : FileFilterIndex::getFilterDataDecls(mode))
	{
		const std::vector<std::string> values = mFilterIndex->getKnownValues(type);
		auto list = std::make_shared<OptionListComponent<std::string>>(mWindow, label, true);
		if (type == GENRE_FILTER)
			addGenres(*list, values, *mFilterIndex);
		else
		{
			for (const auto& key : values)
				list->add(valueName(type, key), key, mFilterIndex->isKeyBeingFilteredBy(key, type), false);
		}

		if (!values.empty())
			mMenu.addWithLabel(label, list);
		mFilterOptions[type] = list;
	}
}

bool GuiGamelistFilter::input(InputConfig* config, Input input)
{
	bool consumed = GuiComponent::input(config, input);
	if(consumed)
		return true;

	if(config->isMappedTo(BUTTON_BACK, input) && input.value != 0)
		applyFilters();

	return false;
}

std::vector<HelpPrompt> GuiGamelistFilter::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = mMenu.getHelpPrompts();
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	return prompts;
}

void GuiGamelistFilter::addSystemFilterToMenu()
{	
	CollectionFilter* cf = dynamic_cast<CollectionFilter*>(mFilterIndex);
	if (cf == nullptr)
		return;
	
	mSystemFilter = std::make_shared<OptionListComponent<SystemData*>>(mWindow, _("SYSTEMS"), true);
	
	for (auto system : SystemData::sSystemVector)
		if (!system->isCollection() && system->isGameSystem())
			mSystemFilter->add(system->getFullName(), system, cf->isSystemSelected(system->getName()));

	mMenu.addWithLabel(_("SYSTEMS"), mSystemFilter);
}

void GuiGamelistFilter::applyFilters()
{
	CollectionFilter* collectionFilter = dynamic_cast<CollectionFilter*>(mFilterIndex);

	if (mTextFilter)
		mFilterIndex->setTextFilter(mTextFilter->getValue());

	if (mSystemFilter != nullptr && collectionFilter != nullptr)
	{
		std::vector<SystemData*> sys = mSystemFilter->getSelectedObjects();

		if (es_filter_resets_system_filter(mSystemFilter->hasSelection(), sys.size(), static_cast<size_t>(mSystemFilter->size())))
			collectionFilter->resetSystemFilter();
		else
		{
			for (auto system : SystemData::sSystemVector)
			{
				if (system->isCollection() || !system->isGameSystem())
					continue;

				bool sel = std::find(sys.cbegin(), sys.cend(), system) != sys.cend();
				collectionFilter->setSystemSelected(system->getName(), sel);
			}
		}
	}

	for (std::map<FilterIndexType, std::shared_ptr< OptionListComponent<std::string> >>::const_iterator it = mFilterOptions.cbegin(); it != mFilterOptions.cend(); ++it)
	{
		std::shared_ptr< OptionListComponent<std::string> > optionList = it->second;
		std::vector<std::string> filters = optionList->getSelectedObjects();
		mFilterIndex->setFilter(it->first, &filters);
	}

	if (collectionFilter != nullptr)
		collectionFilter->save();

	auto finalize = mOnFinalizeFunc;

	delete this;

	if (finalize != nullptr)
		finalize();
}
