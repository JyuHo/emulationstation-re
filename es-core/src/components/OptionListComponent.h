#pragma once
#ifndef ES_CORE_COMPONENTS_OPTION_LIST_COMPONENT_H
#define ES_CORE_COMPONENTS_OPTION_LIST_COMPONENT_H

#include "GuiComponent.h"
#include "Log.h"
#include "Window.h"
#include "LocaleES.h"
#include "ThemeData.h"
#include "components/MultiLineMenuEntry.h"
#include "components/MenuComponent.h"
#include "TextToSpeech.h"

#include <functional>
#include <memory>
#include <thread>
#include <tuple>

// Used to display a list of options.
// Can select one or multiple options.

// if !multiSelect
// * <- curEntry ->

// always
// * press a -> open full list

#define CHECKED_PATH ":/checkbox_checked.svg"
#define UNCHECKED_PATH ":/checkbox_unchecked.svg"

#include "components/OptionListComponent.inl"

#endif   // ES_CORE_COMPONENTS_OPTION_LIST_COMPONENT_H
