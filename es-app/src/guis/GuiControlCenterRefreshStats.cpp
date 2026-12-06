#include "guis/GuiControlCenter.h"

#include "InputConfig.h"
#include "LocaleES.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "guis/GuiControlCenterSystemInfo.h"
#include "utils/FileSystemUtil.h"

using namespace ControlCenterSystem;

#include <SDL3/SDL_keycode.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

// System statistics shown on the control center footer.
//
// RAM is parsed from /proc/meminfo while VRAM is discovered from the DRM
// driver sysfs entries; both paths degrade to an unavailable entry when the
// files are missing so the UI can simply hide the value. The formatted
// string is intentionally compact to fit the small footer row.
void GuiControlCenter::refreshStats()
{
	const MemoryUsage ram = readSystemRam();
	const MemoryUsage vram = readGpuVram();
	const bool ramWasAvailable = mRamAvailable;
	const bool vramWasAvailable = mVramAvailable;

	mRamAvailable = ram.available;
	mVramAvailable = vram.available;
	mRamPercent = ram.percent;
	mVramPercent = vram.percent;
	mRamValue->setText(ram.available ? formatUsage(ram) : "");
	mVramValue->setText(vram.available ? formatUsage(vram) : "");

	if ((ramWasAvailable != mRamAvailable || vramWasAvailable != mVramAvailable) && mPage == Page::Main)
		relayout();
}

void GuiControlCenter::refreshSaveRows()
{
	if (saveItemCount() == 0)
	{
		mEmptyStates->setVisible(true);
		for (auto& row : mSaveRows)
			row->setVisible(false);
		for (auto& thumb : mSaveThumbs)
			thumb->setVisible(false);
		return;
	}

	mEmptyStates->setVisible(false);
	mSaveSelected = std::clamp(mSaveSelected, 0, saveItemCount() - 1);
	if (mSaveSelected < mSaveOffset)
		mSaveOffset = mSaveSelected;
	if (mSaveSelected >= mSaveOffset + VisibleSaveRows)
		mSaveOffset = mSaveSelected - VisibleSaveRows + 1;

	for (int i = 0; i < VisibleSaveRows; ++i)
	{
		const int index = mSaveOffset + i;
		if (index >= saveItemCount())
		{
			mSaveRows[i]->setVisible(false);
			mSaveThumbs[i]->setVisible(false);
			continue;
		}

		const int stateIndex = index - (canCreateState() ? 1 : 0);
		mSaveThumbs[i]->setVisible(false);
		if (canCreateState() && index == 0)
			mSaveRows[i]->setText(_("CREATE NEW STATE"));
		else if (stateIndex >= 0 && stateIndex < static_cast<int>(mSaveStates.size()))
		{
			const ControlCenterSaveState& state = mSaveStates[stateIndex];
			mSaveRows[i]->setText(state.label + "\n" + state.date);

			if (!state.thumbnail.empty() && Utils::FileSystem::exists(state.thumbnail))
			{
				if (mSaveThumbs[i]->getImagePath() != state.thumbnail)
					mSaveThumbs[i]->setImage(state.thumbnail);
				mSaveThumbs[i]->setVisible(true);
			}
		}
		mSaveRows[i]->setColor(index == mSaveSelected ? mSelectedColor : mTextColor);
		mSaveRows[i]->setVisible(true);
	}
}
