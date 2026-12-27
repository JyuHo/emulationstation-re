#pragma once

#include "ThemeData.h"

// The colors of the panel shown over a game, from the ones of the menus
namespace ControlCenterColors
{
	constexpr unsigned int WARNING = 0xFF5A5AFF;

	inline unsigned int text()
	{
		return ThemeData::getMenuTheme()->Text.color;
	}
	inline unsigned int dim()
	{
		return ThemeData::getMenuTheme()->TextSmall.color;
	}
	inline unsigned int title()
	{
		return ThemeData::getMenuTheme()->Title.color;
	}
	inline unsigned int hint()
	{
		return (text() & 0xFFFFFF00u) | 0xB0u;
	}
	inline unsigned int selected()
	{
		return ThemeData::getMenuTheme()->Text.selectedColor;
	}
	inline unsigned int selector()
	{
		return ThemeData::getMenuTheme()->Text.selectorColor;
	}
}   // namespace ControlCenterColors
