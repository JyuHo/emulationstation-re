// Compares the option list state and rules, now in Rust, with the C++ OptionListComponent it
// replaced (reference/OldOptionList.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldOptionList.h"

#include "es_rust_option_list.h"
#include "utils/RustText.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <random>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 12)
			printf("FAILED %s\n", what.c_str());
	}

	const std::vector<std::string> NAMES = {
		"",
		" ",
		"  ",
		"one",
		"ONE",
		"One",
		"two",
		"  two  ",
		"\ttabbed\n",
		"caf\xc3\xa9",
		"CAF\xc3\x89",
		"\xe6\x97\xa5\xe6\x9c\xac",
		"bad\xff\xfe",
		std::string("nul\0name", 8),
		"a, b, c",
		"a longer name that has spaces around it ",
		"group",
	};

	const std::vector<std::string> DESCRIPTIONS = {
		"",
		"a description",
		"line 1\r\nline 2",
		"caf\xc3\xa9",
		"bad\xff\xfe",
		std::string("desc\0nul", 8),
	};

	const char* const COUNT_FORMATS[] = {
		"%i SELECTED",
		"%i S\xc3\x89LECTIONN\xc3\x89(S)",
		"%i s\xc3\xa9lectionn\xc3\xa9(s)",
		"none",
		"%i items chosen with a much longer translation that passes the small buffer of the old code and keeps going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going and going",
	};

	std::string nam()
	{
		return NAMES[below(static_cast<int>(NAMES.size()))];
	}

	std::string description()
	{
		return DESCRIPTIONS[below(static_cast<int>(DESCRIPTIONS.size()))];
	}

	int object()
	{
		static const int OBJECTS[] = { 0, 1, 2, 3, 4, 5, 7, 11, 13, 21, 34, 55 };
		return OBJECTS[below(static_cast<int>(sizeof(OBJECTS) / sizeof(OBJECTS[0])))];
	}

	struct FillEntry
	{
		std::string name;
		std::string description;
		int object = 0;
		bool selected = false;
		bool treeChild = false;
		bool distinct = true;
	};

	std::vector<FillEntry> randomFill()
	{
		std::vector<FillEntry> entries;
		for (int i = 0, count = below(5); i < count; ++i)
		{
			FillEntry entry;
			entry.name = nam();
			entry.description = description();
			entry.object = object();
			entry.selected = yes();
			entry.treeChild = yes();
			entry.distinct = below(4) != 0;
			entries.push_back(entry);
		}
		return entries;
	}

	// Mimics the C++ count format callback: ngettext gives the format, snprintf writes into 256 bytes.
	std::function<std::string(int)> makeCountText(const std::string& format)
	{
		return [format](int count)
		{
			char strbuf[256];
			snprintf(strbuf, sizeof(strbuf), format.c_str(), count);
			return std::string(strbuf);
		};
	}

	struct SameTarget
	{
		const void* list;
		int target;
	};

	struct NewOptionList
	{
		EsOptionList* state;
		std::vector<int> objects;
		int firstSelected = 0;
		bool multi;
		bool alive = true;

		std::function<bool(int, int)> same;
		std::function<std::string(int)> countText = makeCountText("%i SELECTED");
		std::function<std::string(const std::string&)> translateName = [](const std::string& name)
		{
			return name;
		};
		std::function<int(const std::string&)> stringObject = [](const std::string&)
		{
			return 0;
		};

		bool callbackEnabled = false;
		int callbackCalls = 0;
		int callbackThrows = 0;
		int lastCallbackObject = 0;
		bool hasLastCallback = false;

		std::string displayedText;
		int displayUpdates = 0;

		int spokenCount = 0;
		std::string lastSpoken;

		std::vector<std::string> warnings;

		std::function<void()> pendingAction;
		int appliedFills = 0;

		NewOptionList(bool multiSelect, bool showNames, std::function<bool(int, int)> sameFunction)
		    : state(es_option_list_new(multiSelect, showNames)), multi(multiSelect), same(std::move(sameFunction))
		{
		}

		~NewOptionList()
		{
			destroy();
		}

		void destroy()
		{
			alive = false;
			if (state != nullptr)
			{
				es_option_list_free(state);
				state = nullptr;
			}
		}

		static void countTextCallback(void* context, int32_t count, void* out, EsAppend append)
		{
			const std::string text = static_cast<NewOptionList*>(context)->countText(static_cast<int>(count));
			if (!text.empty())
				append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
		}

		static void warnCallback(void* context, EsText message)
		{
			static_cast<NewOptionList*>(context)->warnings.push_back(Utils::RustText::text(message));
		}

		static bool sameCallback(void* context, int32_t index)
		{
			const SameTarget* target = static_cast<const SameTarget*>(context);
			const NewOptionList* list = static_cast<const NewOptionList*>(target->list);
			return list->same(list->objects.at(static_cast<size_t>(index)), target->target);
		}

		int size() const
		{
			return es_option_list_size(state);
		}

		bool hasSelection() const
		{
			return es_option_list_has_selection(state);
		}

		std::vector<int> getSelectedObjects() const
		{
			std::vector<int> selected;
			for (int32_t i = 0, count = es_option_list_size(state); i < count; ++i)
				if (es_option_list_entry_selected(state, i))
					selected.push_back(objects.at(static_cast<size_t>(i)));
			return selected;
		}

		int getSelected() const
		{
			return getSelectedObjects().at(0);
		}

		std::string getSelectedName() const
		{
			std::string name;
			es_option_list_selected_name(state, &name, Utils::RustText::append);
			return name;
		}

		int getSelectedIndex() const
		{
			return es_option_list_selected_index(state);
		}

		int getSelectedId()
		{
			return es_option_list_selected_id(state, this, &NewOptionList::warnCallback);
		}

		bool changed()
		{
			SameTarget target{ this, firstSelected };
			return es_option_list_changed(state, &target, &NewOptionList::sameCallback);
		}

		std::string getItemDisplayName(int obj)
		{
			SameTarget target{ this, obj };
			std::string name;
			es_option_list_item_display_name(state, &target, &NewOptionList::sameCallback, &name, Utils::RustText::append);
			return name;
		}

		void notify()
		{
			std::string text;
			const EsOptionListShown shown = es_option_list_shown(state, this, &NewOptionList::countTextCallback, &text, Utils::RustText::append);
			if (shown == ES_OPTION_LIST_SHOWN_SINGLE || shown == ES_OPTION_LIST_SHOWN_NAMES || shown == ES_OPTION_LIST_SHOWN_COUNT)
			{
				displayedText = text;
				++displayUpdates;
			}

			if (callbackEnabled)
			{
				const int id = es_option_list_selected_id(state, this, &NewOptionList::warnCallback);
				if (objects.empty())
					++callbackThrows;
				else
				{
					lastCallbackObject = objects.at(static_cast<size_t>(id));
					hasLastCallback = true;
					++callbackCalls;
				}
			}
		}

		void addEx(const std::string& name, const std::string& description, int obj, bool selected, bool treeChild = false, bool distinct = true)
		{
			const int32_t index = es_option_list_add_ex(state, Utils::RustText::view(name), Utils::RustText::view(description), selected, treeChild, distinct);
			if (index < 0)
				return;
			objects.push_back(obj);
			if (selected)
				firstSelected = obj;
			notify();
		}

		void add(const std::string& name, int obj, bool selected, bool distinct = true, bool treeChild = false)
		{
			const int32_t index = es_option_list_add(state, Utils::RustText::view(name), selected, distinct, treeChild);
			if (index < 0)
				return;
			objects.push_back(obj);
			if (selected)
				firstSelected = obj;
			notify();
		}

		void addRange(const std::vector<std::string> values, const std::string selectedValue = "")
		{
			for (const auto& value : values)
				add(translateName(std::string(value.c_str())), stringObject(value), selectedValue == value);
			if (es_option_list_finish_range(state))
				notify();
		}

		void addRange(const std::vector<std::pair<std::string, int>> values, int selectedValue)
		{
			for (const auto& value : values)
				add(std::string(value.first.c_str()), value.second, selectedValue == value.second);
			if (es_option_list_finish_range(state))
				notify();
		}

		void addRange(const std::vector<std::tuple<std::string, std::string, int>> values, int selectedValue)
		{
			for (auto value : values)
				addEx(std::get<0>(value), std::get<1>(value), std::get<2>(value), selectedValue == std::get<2>(value));
			if (es_option_list_finish_range(state))
				notify();
		}

		void addGroup(const std::string& name)
		{
			es_option_list_add_group(state, Utils::RustText::view(name));
		}

		OldOptionList::Removal remove(const std::string& name)
		{
			const EsOptionListRemoval removed = es_option_list_remove(state, Utils::RustText::view(name));
			if (removed.index < 0)
				return { -1, false };
			objects.erase(objects.begin() + removed.index);
			if (removed.selectedFirst)
				notify();
			return { removed.index, removed.selectedFirst };
		}

		void clear()
		{
			es_option_list_clear(state);
			objects.clear();
		}

		void selectFirstItem()
		{
			es_option_list_select_first(state);
			notify();
		}

		void selectAll()
		{
			es_option_list_select_all(state);
			notify();
		}

		void selectNone()
		{
			es_option_list_select_none(state);
			notify();
		}

		OldOptionList::Move moveSelection(bool right)
		{
			const size_t before = warnings.size();
			const bool moved = es_option_list_move(state, right, this, &NewOptionList::warnCallback);
			const bool warned = warnings.size() > before;
			if (!moved)
				return { false, false };
			notify();
			lastSpoken = getSelectedName();
			++spokenCount;
			return { true, warned };
		}

		bool popupToggle(int index)
		{
			const bool selected = es_option_list_toggle(state, index);
			notify();
			return selected;
		}

		bool popupChoose(int index)
		{
			const bool done = es_option_list_choose(state, index, this, &NewOptionList::warnCallback);
			notify();
			return done;
		}

		OldOptionList::Help help() const
		{
			const EsOptionListHelp help = es_option_list_help(state);
			return { help.change, help.select };
		}

		OldOptionList::Display shown()
		{
			OldOptionList::Display display;
			std::string text;
			const EsOptionListShown shown = es_option_list_shown(state, this, &NewOptionList::countTextCallback, &text, Utils::RustText::append);
			switch (shown)
			{
			case ES_OPTION_LIST_SHOWN_NOTHING:
				display.shown = OldOptionList::Shown::Nothing;
				break;
			case ES_OPTION_LIST_SHOWN_SINGLE:
				display.shown = OldOptionList::Shown::Single;
				display.text = text;
				break;
			case ES_OPTION_LIST_SHOWN_NAMES:
				display.shown = OldOptionList::Shown::Names;
				display.text = text;
				break;
			case ES_OPTION_LIST_SHOWN_COUNT:
				display.shown = OldOptionList::Shown::Count;
				display.text = text;
				break;
			}
			return display;
		}

		bool pressOk()
		{
			if (es_option_list_size(state) > 0)
				open();
			return true;
		}

		void open()
		{
			es_option_list_popup_opened(state);
		}

		void receiveFill(const std::function<void()>& action)
		{
			if (!alive)
				return;
			pendingAction = action;
			if (es_option_list_request_fill(state))
				applyPendingFill();
		}

		void onPopupClosed(std::vector<std::function<void()>>& uiQueue)
		{
			if (!es_option_list_popup_closed(state))
				return;
			uiQueue.push_back([this]
			    {
					if (alive && es_option_list_can_apply_fill(state))
						applyPendingFill(); });
		}

		void applyPendingFill()
		{
			auto fill = pendingAction;
			pendingAction = nullptr;
			es_option_list_take_fill(state);
			if (fill)
			{
				++appliedFills;
				fill();
			}
		}

		void refill(const std::function<void()>& fill)
		{
			const int initial = firstSelected;
			const int current = hasSelection() ? getSelected() : initial;

			es_option_list_clear(state);
			objects.clear();
			firstSelected = 0;
			fill();

			SameTarget target{ this, current };
			const bool selectedFirst = es_option_list_refill_finish(state, !same(current, initial), &target, &NewOptionList::sameCallback);
			if (selectedFirst)
				notify();
			notify();
		}
	};

	void fillList(OldOptionList::List& list, const std::vector<FillEntry>& entries)
	{
		for (const auto& entry : entries)
			list.addEx(entry.name, entry.description, entry.object, entry.selected, entry.treeChild, entry.distinct);
	}

	void fillList(NewOptionList& list, const std::vector<FillEntry>& entries)
	{
		for (const auto& entry : entries)
			list.addEx(entry.name, entry.description, entry.object, entry.selected, entry.treeChild, entry.distinct);
	}

	void compareState(OldOptionList::List& old, NewOptionList& now, const std::string& where)
	{
		check(now.size() == static_cast<int>(old.size()), where + ": size");
		check(now.hasSelection() == old.hasSelection(), where + ": has selection");
		check(now.getSelectedName() == old.getSelectedName(), where + ": selected name");
		check(now.getSelectedIndex() == old.getSelectedIndex(), where + ": selected index");
		check(now.firstSelected == old.firstSelected, where + ": first selected");
		check(now.objects.size() == old.entries.size(), where + ": objects size");
		check(old.multiSelect == now.multi, where + ": multi select");

		const int count = es_option_list_size(now.state);
		for (int i = 0; i < count && i < static_cast<int>(old.entries.size()); ++i)
		{
			const OldOptionList::Entry& expected = old.entries.at(static_cast<size_t>(i));
			std::string name, description, group;
			const bool hasName = es_option_list_entry_name(now.state, i, &name, Utils::RustText::append);
			const bool hasDescription = es_option_list_entry_description(now.state, i, &description, Utils::RustText::append);
			const bool hasGroup = es_option_list_entry_group(now.state, i, &group, Utils::RustText::append);
			check(hasName && hasDescription && hasGroup, where + ": entry texts present");
			check(name == expected.name, where + ": entry name");
			check(description == expected.description, where + ": entry description");
			check(group == expected.group, where + ": entry group");
			check(es_option_list_entry_selected(now.state, i) == expected.selected, where + ": entry selected");
			check(es_option_list_entry_tree_child(now.state, i) == expected.treeChild, where + ": entry tree child");
			check(now.objects.at(static_cast<size_t>(i)) == expected.object, where + ": entry object");
		}

		const OldOptionList::Display oldShown = old.shown();
		const OldOptionList::Display newShown = now.shown();
		check(oldShown.shown == newShown.shown, where + ": shown kind");
		check(oldShown.text == newShown.text, where + ": shown text");

		const OldOptionList::Help oldHelp = old.help();
		const OldOptionList::Help newHelp = now.help();
		check(oldHelp.change == newHelp.change && oldHelp.select == newHelp.select, where + ": help");

		check(es_option_list_popup_open(now.state) == old.popupOpen, where + ": popup open");
		check(es_option_list_has_pending_fill(now.state) == old.pendingFill, where + ": pending fill");
		check(es_option_list_can_apply_fill(now.state) == (old.pendingFill && !old.popupOpen), where + ": can apply fill");

		check(now.displayedText == old.displayedText, where + ": displayed text");
		check(now.displayUpdates == old.displayUpdates, where + ": display updates");
		check(now.callbackCalls == old.callbackCalls, where + ": callback calls");
		check(now.callbackThrows == old.callbackThrows, where + ": callback throws");
		check(now.hasLastCallback == old.hasLastCallback, where + ": has last callback object");
		if (old.hasLastCallback)
			check(now.lastCallbackObject == old.lastCallbackObject, where + ": last callback object");
		check(now.spokenCount == old.spokenCount, where + ": spoken count");
		check(now.lastSpoken == old.lastSpoken, where + ": last spoken");
		check(now.warnings == old.warnings, where + ": warnings");
		check(now.appliedFills == old.appliedFills, where + ": applied fills");
	}

	void oneCase()
	{
		static const std::vector<std::function<bool(int, int)>> SAME_FUNCTIONS = {
			[](int a, int b)
			{ return a == b; },
			[](int a, int b)
			{ return a % 3 == b % 3; },
			[](int a, int b)
			{ return a % 5 == b % 5; },
		};

		const std::function<bool(int, int)> same = SAME_FUNCTIONS[below(static_cast<int>(SAME_FUNCTIONS.size()))];
		const bool multi = yes();
		const bool showNames = yes();
		OldOptionList::List old(multi, showNames);
		NewOptionList now(multi, showNames, same);
		old.same = same;
		old.callbackEnabled = below(2) == 0;
		now.callbackEnabled = old.callbackEnabled;

		std::map<std::string, int> stringIds;
		int nextStringObject = 100;
		const std::function<int(const std::string&)> objectOfString = [&stringIds, &nextStringObject](const std::string& value)
		{
			auto it = stringIds.find(value);
			if (it == stringIds.end())
			{
				it = stringIds.emplace(value, nextStringObject).first;
				++nextStringObject;
			}
			return it->second;
		};
		old.stringObject = objectOfString;
		now.stringObject = objectOfString;

		const std::string localeFormat = COUNT_FORMATS[below(static_cast<int>(std::size(COUNT_FORMATS)))];
		old.countText = makeCountText(localeFormat);
		now.countText = old.countText;

		const int translation = below(3);
		if (translation == 1)
		{
			old.translateName = [](const std::string& name)
			{
				return OldOptionList::upper(name);
			};
			now.translateName = old.translateName;
		}
		else if (translation == 2)
		{
			old.translateName = [](const std::string& name)
			{
				return "L:" + name;
			};
			now.translateName = old.translateName;
		}

		std::vector<std::function<void()>> uiQueue;
		auto runQueue = [&]()
		{
			auto queue = std::move(uiQueue);
			uiQueue.clear();
			for (auto& action : queue)
				action();
		};

		for (int step = 0, steps = 1 + below(22); step < steps; ++step)
		{
			const int operation = below(28);
			const std::string where = "step " + std::to_string(step) + " op " + std::to_string(operation);

			switch (operation)
			{
			case 0:
			case 1:
			{
				const std::string name = nam();
				const std::string desc = description();
				const int obj = object();
				const bool selected = yes();
				const bool treeChild = yes();
				const bool distinct = yes();
				old.addEx(name, desc, obj, selected, treeChild, distinct);
				now.addEx(name, desc, obj, selected, treeChild, distinct);
				break;
			}
			case 2:
			case 3:
			{
				const std::string name = nam();
				const int obj = object();
				const bool selected = yes();
				const bool distinct = yes();
				const bool treeChild = yes();
				old.add(name, obj, selected, distinct, treeChild);
				now.add(name, obj, selected, distinct, treeChild);
				break;
			}
			case 4:
			{
				const std::string name = nam();
				old.addGroup(name);
				now.addGroup(name);
				break;
			}
			case 5:
			{
				const std::string name = nam();
				const OldOptionList::Removal oldRemoval = old.remove(name);
				const OldOptionList::Removal newRemoval = now.remove(name);
				check(oldRemoval.index == newRemoval.index && oldRemoval.selectedFirst == newRemoval.selectedFirst, where + ": removal result");
				break;
			}
			case 6:
				old.clear();
				now.clear();
				break;
			case 7:
				old.selectFirstItem();
				now.selectFirstItem();
				break;
			case 8:
				old.selectAll();
				now.selectAll();
				break;
			case 9:
				old.selectNone();
				now.selectNone();
				break;
			case 10:
			{
				check(old.getSelectedName() == now.getSelectedName(), where + ": getSelectedName");
				check(old.getSelectedIndex() == now.getSelectedIndex(), where + ": getSelectedIndex");
				check(old.getSelectedId() == now.getSelectedId(), where + ": getSelectedId");
				check(old.hasSelection() == now.hasSelection(), where + ": hasSelection");
				check(static_cast<int>(old.size()) == now.size(), where + ": size");
				break;
			}
			case 11:
			{
				std::vector<std::string> values;
				for (int i = 0, count = below(5); i < count; ++i)
					values.push_back(nam());
				const std::string selectedValue = yes() ? nam() : "";
				old.addRange(values, selectedValue);
				now.addRange(values, selectedValue);
				break;
			}
			case 12:
			{
				std::vector<std::pair<std::string, int>> values;
				for (int i = 0, count = below(5); i < count; ++i)
					values.emplace_back(nam(), object());
				const int selectedValue = yes() ? object() : -1;
				old.addRange(values, selectedValue);
				now.addRange(values, selectedValue);
				break;
			}
			case 13:
			{
				std::vector<std::tuple<std::string, std::string, int>> values;
				for (int i = 0, count = below(5); i < count; ++i)
					values.emplace_back(nam(), description(), object());
				const int selectedValue = yes() ? object() : -1;
				old.addRange(values, selectedValue);
				now.addRange(values, selectedValue);
				break;
			}
			case 14:
			{
				const int obj = object();
				check(old.getItemDisplayName(obj) == now.getItemDisplayName(obj), where + ": getItemDisplayName");
				break;
			}
			case 15:
				check(old.changed() == now.changed(), where + ": changed");
				break;
			case 16:
			{
				const bool right = yes();
				const OldOptionList::Move oldMove = old.moveSelection(right);
				const OldOptionList::Move newMove = now.moveSelection(right);
				check(oldMove.moved == newMove.moved && oldMove.warned == newMove.warned, where + ": move result");
				break;
			}
			case 17:
			{
				if (old.size() > 0 && now.size() > 0)
				{
					const int index = below(now.size());
					check(old.popupToggle(index) == now.popupToggle(index), where + ": popup toggle result");
				}
				break;
			}
			case 18:
			{
				if (old.size() > 0 && now.size() > 0)
				{
					const int index = below(now.size());
					check(old.popupChoose(index) == now.popupChoose(index), where + ": popup choose result");
				}
				break;
			}
			case 19:
				check(old.pressOk() == now.pressOk(), where + ": press ok");
				break;
			case 20:
				old.open();
				now.open();
				break;
			case 21:
				old.onPopupClosed(uiQueue);
				now.onPopupClosed(uiQueue);
				break;
			case 22:
			{
				const std::vector<FillEntry> fill = randomFill();
				old.receiveFill([&old, fill]
				    { old.refill([&old, fill]
					      { fillList(old, fill); }); });
				now.receiveFill([&now, fill]
				    { now.refill([&now, fill]
					      { fillList(now, fill); }); });
				break;
			}
			case 23:
				runQueue();
				break;
			case 24:
				old.callbackEnabled = !old.callbackEnabled;
				now.callbackEnabled = old.callbackEnabled;
				break;
			case 25:
			{
				if (!multi)
				{
					const std::vector<FillEntry> fill = randomFill();
					old.refill([&old, fill]
					    { fillList(old, fill); });
					now.refill([&now, fill]
					    { fillList(now, fill); });
				}
				break;
			}
			case 26:
				old.onSelectedChanged();
				now.notify();
				break;
			default:
			{
				// A locale change for the count text and the names of addRange
				if (yes())
				{
					old.countText = makeCountText(COUNT_FORMATS[below(static_cast<int>(std::size(COUNT_FORMATS)))]);
					now.countText = old.countText;
				}
				else
				{
					const int kind = below(3);
					if (kind == 0)
						old.translateName = [](const std::string& name)
						{ return name; };
					else if (kind == 1)
						old.translateName = [](const std::string& name)
						{ return OldOptionList::upper(name); };
					else
						old.translateName = [](const std::string& name)
						{ return "L:" + name; };
					now.translateName = old.translateName;
				}
				break;
			}
			}

			compareState(old, now, where);
		}

		runQueue();
		compareState(old, now, "final");

		// A queued fill for a component that is gone must not run.
		const std::vector<FillEntry> fill = randomFill();
		old.open();
		now.open();
		old.receiveFill([&old, fill]
		    { old.refill([&old, fill]
			      { fillList(old, fill); }); });
		now.receiveFill([&now, fill]
		    { now.refill([&now, fill]
			      { fillList(now, fill); }); });
		old.onPopupClosed(uiQueue);
		now.onPopupClosed(uiQueue);
		old.alive = false;
		now.destroy();
		runQueue();
		check(old.appliedFills == now.appliedFills, "destroyed: applied fills");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 1500; ++i)
		oneCase();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
