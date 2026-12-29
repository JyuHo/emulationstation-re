// Template implementation of the option selector. It is kept out of the header
// so the public declaration stays short; every method is still inline because
// OptionListComponent is instantiated for app-specific types (SystemData*,
// FilterFunc) that es-core cannot enumerate for explicit instantiation.
//
// The state and rules of the list are in Rust (es-utils/src/option_list.rs). C++
// keeps the objects T at the same indexes and builds the components.

#include "es_rust_option_list.h"
#include "utils/RustText.h"

#include <cstdio>
#include <cstring>
#include <deque>

template <typename T>
class OptionListComponent : public GuiComponent
{
  private:
	struct SameContext
	{
		const std::deque<T>* objects;
		const T* target;
	};

	static bool isSameObject(void* context, int32_t index)
	{
		const SameContext* same = static_cast<const SameContext*>(context);
		return same->objects->at(static_cast<size_t>(index)) == *same->target;
	}

	static void warnSelectedId(void*, EsText message)
	{
		LOG(LogWarning) << Utils::RustText::text(message);
	}

	static void appendSelectedCount(void*, int32_t count, void* out, EsAppend append)
	{
		char strbuf[256];
		snprintf(strbuf, sizeof(strbuf), ngettext("%i SELECTED", "%i SELECTED", static_cast<int>(count)), static_cast<int>(count));
		append(out, reinterpret_cast<const uint8_t*>(strbuf), strlen(strbuf));
	}

	class OptionListPopup : public GuiComponent
	{
	  private:
		MenuComponent mMenu;
		OptionListComponent<T>* mParent;
		// A selection callback may delete the parent before this popup.
		std::shared_ptr<bool> mParentAlive;
		// for select all/none

		struct CheckBoxElement
		{
			ImageComponent* checkbox;
		};

		std::vector<CheckBoxElement> mCheckBoxes;

	  public:
		OptionListPopup(Window* window, OptionListComponent<T>* parent, const std::string& title, const std::function<void(T& data, ComponentListRow& row)> callback = nullptr)
		    : GuiComponent(window),
		      mMenu(window, title.c_str()), mParent(parent), mParentAlive(parent->mAlive)
		{
			auto menuTheme = ThemeData::getMenuTheme();
			auto font = menuTheme->Text.font;
			auto color = menuTheme->Text.color;

			//	if (parent->mMultiSelect && parent->mMultiSelectShowNames)
			//		font = menuTheme->TextSmall.font;

			ComponentListRow row;

			const int32_t count = es_option_list_size(mParent->mState);
			for (int32_t index = 0; index < count; ++index)
			{
				row.elements.clear();

				std::string name, description, group;
				es_option_list_entry_name(mParent->mState, index, &name, Utils::RustText::append);
				es_option_list_entry_description(mParent->mState, index, &description, Utils::RustText::append);
				es_option_list_entry_group(mParent->mState, index, &group, Utils::RustText::append);
				const bool selected = es_option_list_entry_selected(mParent->mState, index);
				const bool treeChild = es_option_list_entry_tree_child(mParent->mState, index);

				if (callback != nullptr)
				{
					callback(mParent->mObjects.at(static_cast<size_t>(index)), row);

					if (mParent->mMultiSelect)
					{
						row.makeAcceptInputHandler([this, index]
						    {
							es_option_list_toggle(mParent->mState, index);
							mParent->onSelectedChanged(); });
					}
					else
					{
						row.makeAcceptInputHandler([this, index]
						    {
							es_option_list_choose(mParent->mState, index, nullptr, &OptionListComponent<T>::warnSelectedId);
							mParent->onSelectedChanged();
							delete this; });
					}
				}
				else
				{
					if (!description.empty())
						row.addElement(std::make_shared<MultiLineMenuEntry>(mWindow, Utils::String::toUpper(name), description), true);
					else
					{
						auto text = std::make_shared<TextComponent>(mWindow, treeChild ? "      " + Utils::String::toUpper(name) : Utils::String::toUpper(name), font, color);
						if (EsLocale::isRTL())
							text->setHorizontalAlignment(Alignment::ALIGN_RIGHT);

						row.addElement(text, true);
					}

					if (mParent->mMultiSelect)
					{
						// add checkbox
						auto checkbox = std::make_shared<ImageComponent>(mWindow);
						checkbox->setImage(selected ? CHECKED_PATH : UNCHECKED_PATH);
						checkbox->setResize(0, font->getLetterHeight());
						row.addElement(checkbox, false);

						CheckBoxElement el;
						el.checkbox = checkbox.get();
						mCheckBoxes.push_back(el);

						// input handler
						// update checkbox state & selected value
						// (the row owns the checkbox, so the handler can hold a plain pointer)
						row.makeAcceptInputHandler([this, index, box = el.checkbox]
						    {
							const bool nowSelected = es_option_list_toggle(mParent->mState, index);
							box->setImage(nowSelected ? CHECKED_PATH : UNCHECKED_PATH);
							mParent->onSelectedChanged(); });
					}
					else
					{
						// input handler for non-multiselect
						// update selected value and close
						row.makeAcceptInputHandler([this, index]
						    {
							es_option_list_choose(mParent->mState, index, nullptr, &OptionListComponent<T>::warnSelectedId);
							mParent->onSelectedChanged();
							delete this; });
					}
				}

				if (!group.empty())
					mMenu.addGroup(group);

				// also set cursor to this row if we're not multi-select and this row is selected
				mMenu.addRow(row, (!mParent->mMultiSelect && selected), false);
			}

			mMenu.addButton(_("BACK"), _("accept"), [this]
			    { delete this; });

			if (mParent->mMultiSelect)
			{
				mMenu.addButton(_("SELECT ALL"), _("select all"), [this]
				    {
						es_option_list_select_all(mParent->mState);
						for (auto& el : mCheckBoxes)
							el.checkbox->setImage(CHECKED_PATH);
						mParent->onSelectedChanged(); });

				mMenu.addButton(_("SELECT NONE"), _("select none"), [this]
				    {
						es_option_list_select_none(mParent->mState);
						for (auto& el : mCheckBoxes)
							el.checkbox->setImage(UNCHECKED_PATH);
						mParent->onSelectedChanged(); });
			}

			if (Renderer::ScreenSettings::fullScreenMenus())
				mMenu.setPosition((Renderer::getScreenWidth() - mMenu.getSize().x()) / 2, (Renderer::getScreenHeight() - mMenu.getSize().y()) / 2);
			else
				mMenu.setPosition((Renderer::getScreenWidth() - mMenu.getSize().x()) / 2, Renderer::getScreenHeight() * 0.15f);

			addChild(&mMenu);
		}

		~OptionListPopup() override
		{
			if (*mParentAlive)
				mParent->onPopupClosed();
		}

		bool input(InputConfig* config, Input input) override
		{
			if (config->isMappedTo(BUTTON_BACK, input) && input.value != 0)
			{
				delete this;
				return true;
			}

			return GuiComponent::input(config, input);
		}

		std::vector<HelpPrompt> getHelpPrompts() override
		{
			auto prompts = mMenu.getHelpPrompts();
			prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
			return prompts;
		}
	};

  public:
	OptionListComponent(Window* window, const std::string& name, bool multiSelect = false, bool multiSelectShowNames = false)
	    : GuiComponent(window), mMultiSelect(multiSelect), mMultiSelectShowNames(multiSelectShowNames),
	      mName(name), mText(window), mLeftArrow(window), mRightArrow(window),
	      mState(es_option_list_new(multiSelect, multiSelectShowNames))
	{
		auto theme = ThemeData::getMenuTheme();

		mAddRowCallback = nullptr;

		mText.setFont(theme->Text.font);
		mText.setColor(theme->Text.color);
		mText.setHorizontalAlignment(ALIGN_CENTER);

		addChild(&mText);

		mLeftArrow.setResize(0, mText.getFont()->getLetterHeight());
		mRightArrow.setResize(0, mText.getFont()->getLetterHeight());

		if (mMultiSelect)
		{
			if (EsLocale::isRTL())
			{
				mLeftArrow.setImage(ThemeData::getMenuTheme()->Icons.arrow);
				mLeftArrow.setColorShift(theme->Text.color);
				mLeftArrow.setFlipX(true);
				addChild(&mLeftArrow);
			}
			else
			{
				mRightArrow.setImage(ThemeData::getMenuTheme()->Icons.arrow);
				mRightArrow.setColorShift(theme->Text.color);
				addChild(&mRightArrow);
			}
		}
		else
		{
			mLeftArrow.setImage(ThemeData::getMenuTheme()->Icons.option_arrow);
			mLeftArrow.setColorShift(theme->Text.color);
			mLeftArrow.setFlipX(true);
			addChild(&mLeftArrow);

			mRightArrow.setImage(ThemeData::getMenuTheme()->Icons.option_arrow);   // ":/option_arrow.svg");
			mRightArrow.setColorShift(theme->Text.color);
			addChild(&mRightArrow);
		}

		setSize(mLeftArrow.getSize().x() + mRightArrow.getSize().x(), theme->Text.font->getHeight());
	}

	~OptionListComponent() override
	{
		*mAlive = false;
		es_option_list_free(mState);
	}

	// Runs query on a worker thread, then replaces the entries with what fill adds.
	// The selection made before the result arrived is kept.
	template <typename R>
	void populateAsync(const std::function<R()>& query, const std::function<void(OptionListComponent<T>*, const R&)>& fill)
	{
		assert(!mMultiSelect);

		auto alive = mAlive;
		auto window = mWindow;
		std::thread([this, alive, window, query, fill]
		    {
			R result = query();
			window->postToUiThread([this, alive, result, fill]
			{
				if (!*alive)
					return;

				mPendingFill = [this, result, fill] { refill<R>(result, fill); };
				if (es_option_list_request_fill(mState))
					applyPendingFill();
			}); })
		    .detach();
	}

	void setColor(unsigned int color) override
	{
		mText.setColor(color);
		mLeftArrow.setColorShift(color);
		mRightArrow.setColorShift(color);
	}

	// handles positioning/resizing of text and arrows
	void onSizeChanged() override
	{
		GuiComponent::onSizeChanged();

		mLeftArrow.setResize(0, mText.getFont()->getLetterHeight());
		mRightArrow.setResize(0, mText.getFont()->getLetterHeight());

		if (mSize.x() < (mLeftArrow.getSize().x() + mRightArrow.getSize().x()))
			LOG(LogWarning) << "OptionListComponent too narrow!";

		mText.setSize(mSize.x() - mLeftArrow.getSize().x() - mRightArrow.getSize().x(), mText.getFont()->getHeight());

		// position
		mLeftArrow.setPosition(0, (mSize.y() - mLeftArrow.getSize().y()) / 2);
		mText.setPosition(mLeftArrow.getPosition().x() + mLeftArrow.getSize().x(), (mSize.y() - mText.getSize().y()) / 2);
		mRightArrow.setPosition(mText.getPosition().x() + mText.getSize().x(), (mSize.y() - mRightArrow.getSize().y()) / 2);
	}

	bool input(InputConfig* config, Input input) override
	{
		if (input.value != 0)
		{
			if (config->isMappedTo(BUTTON_OK, input))
			{
				if (size() > 0)
					open();

				return true;
			}
			if (!mMultiSelect)
			{
				if (config->isMappedLike("left", input))
				{
					if (!es_option_list_move(mState, false, nullptr, &OptionListComponent<T>::warnSelectedId))
						return true;

					onSelectedChanged();
					TextToSpeech::getInstance()->say(getSelectedName());
					return true;
				}
				else if (config->isMappedLike("right", input))
				{
					if (!es_option_list_move(mState, true, nullptr, &OptionListComponent<T>::warnSelectedId))
						return true;

					onSelectedChanged();
					TextToSpeech::getInstance()->say(getSelectedName());
					return true;
				}
			}
		}
		return GuiComponent::input(config, input);
	}

	std::vector<T> getSelectedObjects()
	{
		std::vector<T> ret;
		for (int32_t i = 0, count = es_option_list_size(mState); i < count; ++i)
		{
			if (es_option_list_entry_selected(mState, i))
				ret.push_back(mObjects.at(static_cast<size_t>(i)));
		}

		return ret;
	}

	T getSelected()
	{
		assert(mMultiSelect == false);
		auto selected = getSelectedObjects();
		assert(selected.size() == 1);
		return selected.at(0);
	}

	bool IsMultiSelect()
	{
		return mMultiSelect;
	}

	std::string getSelectedName()
	{
		assert(mMultiSelect == false);

		std::string name;
		es_option_list_selected_name(mState, &name, Utils::RustText::append);
		return name;
	}

	int getSelectedIndex()
	{
		assert(mMultiSelect == false);
		return es_option_list_selected_index(mState);
	}

	void addEx(const std::string& name, const std::string& description, const T& obj, bool selected, bool treeChild = false, bool distinct = true)
	{
		const int32_t index = es_option_list_add_ex(mState, Utils::RustText::view(name), Utils::RustText::view(description), selected, treeChild, distinct);
		if (index < 0)
			return;

		mObjects.push_back(obj);
		if (selected)
			firstSelected = obj;

		onSelectedChanged();
	}

	void add(const std::string& name, const T& obj, bool selected, bool distinct = true, bool treeChild = false)
	{
		const int32_t index = es_option_list_add(mState, Utils::RustText::view(name), selected, distinct, treeChild);
		if (index < 0)
			return;

		mObjects.push_back(obj);
		if (selected)
			firstSelected = obj;

		onSelectedChanged();
	}

	std::string getItemDisplayName(const T& obj)
	{
		SameContext same{ &mObjects, &obj };
		std::string name;
		es_option_list_item_display_name(mState, &same, &OptionListComponent<T>::isSameObject, &name, Utils::RustText::append);
		return name;
	}

	void addRange(const std::vector<std::string> values, const std::string selectedValue = "")
	{
		for (const auto& value : values)
			add(_(value.c_str()), value, selectedValue == value);

		if (es_option_list_finish_range(mState))
			onSelectedChanged();
	}

	void addRange(const std::vector<std::pair<std::string, T>> values, const T selectedValue)
	{
		for (const auto& value : values)
			add(value.first.c_str(), value.second, selectedValue == value.second);

		if (es_option_list_finish_range(mState))
			onSelectedChanged();
	}

	void addRange(const std::vector<std::tuple<std::string, std::string, T>> values, const T selectedValue)
	{
		for (auto value : values)
			addEx(std::get<0>(value), std::get<1>(value), std::get<2>(value), selectedValue == std::get<2>(value));

		if (es_option_list_finish_range(mState))
			onSelectedChanged();
	}

	void addGroup(const std::string name)
	{
		es_option_list_add_group(mState, Utils::RustText::view(name));
	}

	void remove(const std::string& name)
	{
		const EsOptionListRemoval removed = es_option_list_remove(mState, Utils::RustText::view(name));
		if (removed.index < 0)
			return;

		mObjects.erase(mObjects.begin() + removed.index);
		if (removed.selectedFirst)
			onSelectedChanged();
	}

	inline void setSelectedChangedCallback(const std::function<void(const T&)>& callback)
	{
		mSelectedChangedCallback = callback;
	}

	// Opens the list from a row of another component
	void openPopup()
	{
		open();
	}

	void selectAll()
	{
		es_option_list_select_all(mState);
		onSelectedChanged();
	}

	void selectNone()
	{
		es_option_list_select_none(mState);
		onSelectedChanged();
	}

	bool changed()
	{
		SameContext same{ &mObjects, &firstSelected };
		return es_option_list_changed(mState, &same, &OptionListComponent<T>::isSameObject);
	}

	bool hasSelection()
	{
		return es_option_list_has_selection(mState);
	}

	int size()
	{
		return es_option_list_size(mState);
	}

	// size_type
	void selectFirstItem()
	{
		es_option_list_select_first(mState);
		onSelectedChanged();
	}

	void clear()
	{
		es_option_list_clear(mState);
		mObjects.clear();
	}

	inline void invalidate()
	{
		onSelectedChanged();
	}

	void setRowTemplate(std::function<void(T& data, ComponentListRow& row)> callback)
	{
		mAddRowCallback = callback;
	}

  private:
	std::function<void(T& data, ComponentListRow& row)> mAddRowCallback;

	unsigned int getSelectedId()
	{
		assert(mMultiSelect == false);
		return static_cast<unsigned int>(es_option_list_selected_id(mState, nullptr, &OptionListComponent<T>::warnSelectedId));
	}

	void open()
	{
		es_option_list_popup_opened(mState);
		mWindow->pushGui(new OptionListPopup(mWindow, this, mName, mAddRowCallback));
	}

	// The popup holds references into the list, so a fill waits until it is closed.
	void onPopupClosed()
	{
		if (!es_option_list_popup_closed(mState))
			return;

		// A weak_ptr (copying the shared_ptr into this lambda makes GCC 15 report a false
		// -Wmaybe-uninitialized). Other callbacks may still own mAlive, hence the *flag check.
		mWindow->postToUiThread([this, alive = std::weak_ptr<bool>(mAlive)]
		    {
			auto flag = alive.lock();
			if (flag && *flag && es_option_list_can_apply_fill(mState))
				applyPendingFill(); });
	}

	void applyPendingFill()
	{
		auto fill = mPendingFill;
		mPendingFill = nullptr;
		es_option_list_take_fill(mState);
		if (fill)
			fill();
	}

	template <typename R>
	void refill(const R& result, const std::function<void(OptionListComponent<T>*, const R&)>& fill)
	{
		const T initial = firstSelected;
		const T current = hasSelection() ? getSelected() : initial;

		es_option_list_clear(mState);
		mObjects.clear();
		firstSelected = T();
		fill(this, result);

		SameContext same{ &mObjects, &current };
		const bool selectedFirst = es_option_list_refill_finish(mState, current != initial, &same, &OptionListComponent<T>::isSameObject);
		if (selectedFirst)
			onSelectedChanged();
		onSelectedChanged();
	}

	void onSelectedChanged()
	{
		std::string text;
		const EsOptionListShown shown = es_option_list_shown(mState, nullptr, &OptionListComponent<T>::appendSelectedCount, &text, Utils::RustText::append);
		if (shown == ES_OPTION_LIST_SHOWN_SINGLE || shown == ES_OPTION_LIST_SHOWN_NAMES)
		{
			mText.setText(text);
			mText.setSize(0, mText.getSize().y());
			setSize(mText.getSize().x() + mLeftArrow.getSize().x() + mRightArrow.getSize().x() + 24, mText.getSize().y());
			onSizeChanged();
			if (this->getParent())   // hack since theres no "on child size changed" callback atm...
				this->getParent()->onSizeChanged();
		}
		else if (shown == ES_OPTION_LIST_SHOWN_COUNT)
		{
			mText.setText(text);
			mText.setSize(0, mText.getSize().y());
			setSize(mText.getSize().x() + mRightArrow.getSize().x() + 24, mText.getSize().y());
			onSizeChanged();
			if (this->getParent())   // hack since theres no "on child size changed" callback atm...
				this->getParent()->onSizeChanged();
		}

		if (mSelectedChangedCallback)
			mSelectedChangedCallback(mObjects.at(getSelectedId()));
	}

	std::vector<HelpPrompt> getHelpPrompts() override
	{
		std::vector<HelpPrompt> prompts;
		const EsOptionListHelp help = es_option_list_help(mState);
		if (help.change)
			prompts.push_back(HelpPrompt("left/right", _("CHANGE")));

		if (help.select)
			prompts.push_back(HelpPrompt(BUTTON_OK, _("SELECT")));
		return prompts;
	}

	bool mMultiSelect;
	bool mMultiSelectShowNames;

	std::string mName;

	T firstSelected;
	TextComponent mText;
	ImageComponent mLeftArrow;
	ImageComponent mRightArrow;

	// A deque: std::vector<bool> gives proxies, not the bool& that the row template callback takes.
	std::deque<T> mObjects;
	EsOptionList* mState = nullptr;
	std::function<void(const T&)> mSelectedChangedCallback;

	std::function<void()> mPendingFill;
	std::shared_ptr<bool> mAlive = std::make_shared<bool>(true);
};
