#pragma once

// What OptionListComponent did before its state and rules were written in Rust, for the parity test.
// The objects are simulated by integers; comparisons and the localized count are callbacks.

#include "es_rust_text.h"

#include <cstdint>
#include <functional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace OldOptionList
{
	inline std::string upper(std::string text)
	{
		text.resize(es_text_upper(reinterpret_cast<uint8_t*>(text.data()), text.size()));
		return text;
	}

	inline std::string trim(const std::string& text)
	{
		const size_t begin = text.find_first_not_of(" \t\r\n");
		if (begin == std::string::npos)
			return "";
		const size_t end = text.find_last_not_of(" \t\r\n");
		return text.substr(begin, end - begin + 1);
	}

	struct Entry
	{
		std::string name;
		std::string description;
		int object = 0;
		bool selected = false;
		bool treeChild = false;
		std::string group;
	};

	enum class Shown
	{
		Nothing,
		Single,
		Names,
		Count
	};

	struct Display
	{
		Shown shown = Shown::Nothing;
		std::string text;
	};

	struct Help
	{
		bool change = false;
		bool select = false;
	};

	struct Removal
	{
		int index = -1;
		bool selectedFirst = false;
	};

	struct Move
	{
		bool moved = false;
		bool warned = false;
	};

	struct List
	{
		explicit List(bool multiSelect, bool multiSelectShowNames)
		    : multiSelect(multiSelect), multiSelectShowNames(multiSelectShowNames) {}

		bool multiSelect;
		bool multiSelectShowNames;
		bool alive = true;

		std::string group;
		int firstSelected = 0;
		std::vector<Entry> entries;

		std::function<bool(int, int)> same = [](int a, int b)
		{ return a == b; };
		std::function<std::string(int)> countText = [](int count)
		{ return std::to_string(count) + " SELECTED"; };
		std::function<std::string(const std::string&)> translateName = [](const std::string& name)
		{ return name; };
		// Simulates the object of the addRange of strings with a number
		std::function<int(const std::string&)> stringObject = [](const std::string&)
		{ return 0; };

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

		bool popupOpen = false;
		bool pendingFill = false;
		std::function<void()> pendingAction;
		int appliedFills = 0;

		std::size_t size() const
		{
			return entries.size();
		}

		bool hasSelection() const
		{
			for (const auto& entry : entries)
				if (entry.selected)
					return true;
			return false;
		}

		std::vector<int> selectedObjects() const
		{
			std::vector<int> selected;
			for (const auto& entry : entries)
				if (entry.selected)
					selected.push_back(entry.object);
			return selected;
		}

		int getSelected() const
		{
			const auto selected = selectedObjects();
			return selected.at(0);
		}

		std::string getSelectedName() const
		{
			for (const auto& entry : entries)
				if (entry.selected)
					return entry.name;
			return "";
		}

		int getSelectedIndex() const
		{
			for (std::size_t i = 0; i < entries.size(); ++i)
				if (entries.at(i).selected)
					return static_cast<int>(i);
			return -1;
		}

		int getSelectedId()
		{
			for (std::size_t i = 0; i < entries.size(); ++i)
				if (entries.at(i).selected)
					return static_cast<int>(i);
			warnings.push_back("OptionListComponent::getSelectedId() - no selected element found, defaulting to 0");
			return 0;
		}

		Display shown() const
		{
			Display result;
			if (multiSelect && multiSelectShowNames)
			{
				std::string name;
				for (const auto& entry : entries)
				{
					if (!entry.selected)
						continue;
					if (name.empty())
						name = trim(entry.name);
					else
						name = name + ", " + trim(entry.name);
				}
				result.shown = Shown::Names;
				result.text = name;
			}
			else if (multiSelect)
			{
				int x = static_cast<int>(selectedObjects().size());
				result.shown = Shown::Count;
				result.text = countText(x);
			}
			else
			{
				for (const auto& entry : entries)
				{
					if (entry.selected)
					{
						result.shown = Shown::Single;
						result.text = upper(entry.name);
						break;
					}
				}
			}
			return result;
		}

		void onSelectedChanged()
		{
			const Display display = shown();
			if (display.shown != Shown::Nothing)
			{
				displayedText = display.text;
				++displayUpdates;
			}
			if (callbackEnabled)
			{
				const int id = getSelectedId();
				if (entries.empty())
					++callbackThrows;
				else
				{
					lastCallbackObject = entries.at(static_cast<std::size_t>(id)).object;
					hasLastCallback = true;
					++callbackCalls;
				}
			}
		}

		void addEx(const std::string& name, const std::string& description, const int object, bool selected, bool treeChild = false, bool distinct = true)
		{
			if (distinct)
			{
				for (auto it = entries.cbegin(); it != entries.cend(); ++it)
					if (it->name == name)
						return;
			}

			Entry entry;
			entry.name = name;
			entry.description = description;
			entry.object = object;
			entry.selected = selected;
			entry.treeChild = treeChild;
			entry.group = group;
			group = "";

			if (selected)
				firstSelected = object;

			entries.push_back(entry);
			onSelectedChanged();
		}

		void add(const std::string& name, const int object, bool selected, bool distinct = true, bool treeChild = false)
		{
			addEx(name, "", object, selected, treeChild, distinct);
		}

		std::string getItemDisplayName(const int object) const
		{
			for (const auto& entry : entries)
				if (same(entry.object, object))
					return entry.name;
			return "";
		}

		void addRange(const std::vector<std::string> values, const std::string selectedValue = "")
		{
			for (const auto& value : values)
				add(translateName(std::string(value.c_str())), stringObject(value), selectedValue == value);
			if (!hasSelection())
				selectFirstItem();
		}

		void addRange(const std::vector<std::pair<std::string, int>> values, const int selectedValue)
		{
			for (const auto& value : values)
				add(std::string(value.first.c_str()), value.second, selectedValue == value.second);
			if (!hasSelection())
				selectFirstItem();
		}

		void addRange(const std::vector<std::tuple<std::string, std::string, int>> values, const int selectedValue)
		{
			for (auto value : values)
				addEx(std::get<0>(value), std::get<1>(value), std::get<2>(value), selectedValue == std::get<2>(value));
			if (!hasSelection())
				selectFirstItem();
		}

		void addGroup(const std::string name)
		{
			group = name;
		}

		Removal remove(const std::string& name)
		{
			Removal removal;
			for (auto it = entries.cbegin(); it != entries.cend(); ++it)
			{
				if (it->name == name)
				{
					const bool isSelect = it->selected;
					removal.index = static_cast<int>(it - entries.cbegin());
					removal.selectedFirst = isSelect;
					entries.erase(it);
					if (isSelect)
						selectFirstItem();
					break;
				}
			}
			return removal;
		}

		void clear()
		{
			entries.clear();
		}

		void selectFirstItem()
		{
			for (auto& entry : entries)
				entry.selected = false;
			if (!entries.empty())
				entries.at(0).selected = true;
			onSelectedChanged();
		}

		void selectAll()
		{
			for (auto& entry : entries)
				entry.selected = true;
			onSelectedChanged();
		}

		void selectNone()
		{
			for (auto& entry : entries)
				entry.selected = false;
			onSelectedChanged();
		}

		bool changed() const
		{
			const auto selected = selectedObjects();
			if (selected.size() != 1)
				return false;
			return !same(firstSelected, getSelected());
		}

		bool popupToggle(int index)
		{
			entries.at(static_cast<std::size_t>(index)).selected = !entries.at(static_cast<std::size_t>(index)).selected;
			onSelectedChanged();
			return entries.at(static_cast<std::size_t>(index)).selected;
		}

		bool popupChoose(int index)
		{
			entries.at(static_cast<std::size_t>(getSelectedId())).selected = false;
			entries.at(static_cast<std::size_t>(index)).selected = true;
			onSelectedChanged();
			return true;
		}

		Move moveSelection(bool right)
		{
			if (entries.empty())
				return { false, false };
			const bool hadSelection = hasSelection();
			const int i = getSelectedId();
			int next;
			if (right)
				next = (i + 1) % static_cast<int>(entries.size());
			else
			{
				next = i - 1;
				if (next < 0)
					next += static_cast<int>(entries.size());
			}
			entries.at(static_cast<std::size_t>(i)).selected = false;
			entries.at(static_cast<std::size_t>(next)).selected = true;
			onSelectedChanged();
			lastSpoken = getSelectedName();
			++spokenCount;
			return { true, !hadSelection };
		}

		bool pressOk()
		{
			if (!entries.empty())
				open();
			return true;
		}

		void open()
		{
			popupOpen = true;
		}

		void receiveFill(const std::function<void()>& action)
		{
			if (!alive)
				return;
			pendingFill = true;
			pendingAction = action;
			if (!popupOpen)
				applyPendingFill();
		}

		void onPopupClosed(std::vector<std::function<void()>>& uiQueue)
		{
			popupOpen = false;
			if (!pendingFill)
				return;
			uiQueue.push_back([this]
			    {
					if (alive && !popupOpen)
						applyPendingFill(); });
		}

		void applyPendingFill()
		{
			auto fill = pendingAction;
			pendingAction = nullptr;
			pendingFill = false;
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

			entries.clear();
			firstSelected = 0;
			fill();

			if (!same(current, initial))
			{
				for (auto& entry : entries)
				{
					if (!same(entry.object, current))
						continue;

					for (auto& other : entries)
						other.selected = false;

					entry.selected = true;
					break;
				}
			}

			if (!hasSelection())
				selectFirstItem();

			onSelectedChanged();
		}

		Help help() const
		{
			return { !multiSelect, true };
		}
	};
}   // namespace OldOptionList
