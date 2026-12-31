// Theme extras and popup context of the simple game list view: the extras are rebound to the cursor, and the popup
// context remembers which view to return to.

#include "views/gamelist/ISimpleGameListView.h"

#include "BindingManager.h"
#include "LocaleES.h"
#include "utils/RustText.h"
#include "es_rust_ui_final_views.h"

#include <string>

void ISimpleGameListView::setPopupContext(std::shared_ptr<IGameListView> pThis, std::shared_ptr<GuiComponent> parentView, const std::string label, const std::function<void()>& onExitTemporary)   // NOLINT(performance-unnecessary-value-param)
{
	mPopup.list = std::move(pThis);
	mPopup.parent = std::move(parentView);
	mPopup.onExit = onExitTemporary;

	if (mHeaderImage.hasImage())
	{
		std::string title;
		es_final_prefix_space(Utils::RustText::view(_("Games similar to")), Utils::RustText::view(label), &title, Utils::RustText::append);
		mHeaderText.setText(title);   //

		mHeaderImage.setImage("");
		addChild(&mHeaderText);
		removeChild(&mHeaderImage);
	}
}

void ISimpleGameListView::closePopupContext()
{
	if (!mPopup.list)
		return;

	auto exitPopup = mPopup.onExit;

	mPopup.parent.reset();
	mPopup.list.reset();

	if (exitPopup != nullptr)
		exitPopup();
}

void ISimpleGameListView::updateThemeExtrasBindings()
{
	FileData* file = getCursor();
	if (file == nullptr)
		return;

	for (auto extra : mThemeExtras)
		BindingManager::updateBindings(extra, file);
}
