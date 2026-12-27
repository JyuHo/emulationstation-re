#include "ThemeData.h"

#include "Log.h"
#include "Paths.h"
#include "utils/FileSystemUtil.h"

const std::shared_ptr<ThemeData::ThemeMenu>& ThemeData::getMenuTheme()
{
	if (mMenuTheme == nullptr)
	{
		if (mDefaultTheme != nullptr)
			mMenuTheme = std::shared_ptr<ThemeData::ThemeMenu>(new ThemeMenu(mDefaultTheme));
		else
		{
			auto emptyData = ThemeData();
			mMenuTheme = std::shared_ptr<ThemeData::ThemeMenu>(new ThemeMenu(&emptyData));
		}
	}

	return mMenuTheme;
}

void ThemeData::setDefaultTheme(ThemeData* theme)
{
	mDefaultTheme = theme;
	mMenuTheme = nullptr;
};
