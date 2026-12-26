#pragma once

#include "components/TextListComponent.h"

// The rows that the theme draws with an itemTemplate

template <typename T>
void TextListComponent<T>::hideTemplate(Entry& entry)
{
	auto& itemTemplate = entry.data.itemTemplate;
	if (!itemTemplate)
		return;

	if (itemTemplate->isShowing())
		itemTemplate->onHide();

	if (itemTemplate->isVisible())
		itemTemplate->setVisible(false);
}

template <typename T>
void TextListComponent<T>::createTemplate(Entry& entry, bool selected)
{
	auto bindable = getBindable(entry);
	if (bindable == nullptr)
		return;

	auto templ = std::make_shared<CarouselItemTemplate>(entry.name, mWindow);
	templ->setScaleOrigin(0.0f);                                   // rows are laid out from their top-left
	templ->setSize(mSize.x(), es_text_list_row_height(state()));   // fill the row
	templ->isShowing() = isShowing();
	templ->setAmbientOpacity(getOpacity());         // inherit list fade
	templ->loadTemplatedChildren(&mItemTemplate);   // build theme children
	templ->updateBindings(bindable);                // bind row data

	entry.data.itemTemplate = templ;

	if (selected && (templ->selectStoryboard("activate") || templ->selectStoryboard()))
	{
		templ->startStoryboard();
		templ->update(0);
	}
}

template <typename T>
void TextListComponent<T>::renderTemplate(Entry& entry, int row, const Transform4x4f& trans)
{
	auto& itemTemplate = entry.data.itemTemplate;
	if (!itemTemplate->isVisible())
		itemTemplate->setVisible(true);

	if (isShowing() && !itemTemplate->isShowing())
		itemTemplate->onShow();

	itemTemplate->setPosition(0.0f, es_text_list_top(state(), row));
	itemTemplate->render(trans);
}

template <typename T>
void TextListComponent<T>::startTemplateStoryboard(int row, const std::string& name)
{
	if (row < 0 || row >= (int)mEntries.size())
		return;

	auto& itemTemplate = mEntries.at(row).data.itemTemplate;
	if (itemTemplate && (itemTemplate->selectStoryboard(name) || itemTemplate->selectStoryboard()))
	{
		itemTemplate->startStoryboard();
		itemTemplate->update(0);
	}
}
