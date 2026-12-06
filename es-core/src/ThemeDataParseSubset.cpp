#include "ThemeData.h"

#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "components/NinePatchComponent.h"
#include "components/VideoVlcComponent.h"
#include "components/PostProcessShaderComponent.h"
#include "components/StackPanelComponent.h"
#include "components/ClockComponent.h"
#include "components/NetworkIconComponent.h"
#include "components/BatteryIconComponent.h"
#include "components/BatteryTextComponent.h"
#include "components/WebImageComponent.h"
#include "components/RatingComponent.h"
#include "components/RectangleComponent.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/Platform.h"
#include "Log.h"
#include "Settings.h"
#include "SystemConf.h"
#include <algorithm>
#include "LocaleES.h"
#include "anim/ThemeStoryboard.h"
#include "Paths.h"
#include "utils/HtmlColor.h"
#include "utils/VectorEx.h"
#include <unordered_set>

// Parses a subset declaration and its element overrides. Subsets are applied
// on top of the base view, so missing attributes keep the parent value.
bool ThemeData::parseSubset(const pugi::xml_node& node)
{
	if (!node.attribute("subset"))
		return true;

	const std::string subsetAttr = resolvePlaceholders(node.attribute("subset").as_string());
	const std::string nameAttr = resolvePlaceholders(node.attribute("name").as_string());

	if (!subsetAttr.empty())
	{
		std::string displayNameAttr = resolvePlaceholders(node.attribute("displayName").as_string());
		if (displayNameAttr.empty())
			displayNameAttr = nameAttr;

		std::string subSetDisplayNameAttr = resolvePlaceholders(node.attribute("subSetDisplayName").as_string());
		if (subSetDisplayNameAttr.empty())
		{
			std::string byVarName = getVariable("subset." + subsetAttr);
			if (!byVarName.empty())
				subSetDisplayNameAttr = byVarName;
		}

		bool add = true;

		for (const Subset& sb : mSubsets)
		{
			if (sb.subset == subsetAttr && sb.name == nameAttr)
			{
				add = false;
				break;
			}
		}

		if (add)
		{
			/*
			Subset subSet(subsetAttr, nameAttr, displayNameAttr, subSetDisplayNameAttr);

			std::string appliesToAttr = resolvePlaceholders(node.attribute("appliesTo").as_string());
			if (!appliesToAttr.empty())
			    subSet.appliesTo = Utils::String::splitAny(appliesToAttr, ", ", true);
			    */
			mSubsets.emplace_back(subsetAttr, nameAttr, displayNameAttr, subSetDisplayNameAttr);

			std::string appliesToAttr = resolvePlaceholders(node.attribute("appliesTo").as_string());
			if (!appliesToAttr.empty())
				mSubsets.back().appliesTo = Utils::String::splitAny(appliesToAttr, ", ", true);

			//		mSubsets.push_back(subSet);
		}
	}

	if (subsetAttr == "colorset")
	{
		std::string perSystemSetName = Settings::getInstance()->getString("subset." + mSystemThemeFolder + ".colorset");
		if (!perSystemSetName.empty())
		{
			if (nameAttr == perSystemSetName)
			{
				mVariables["subset." + subsetAttr] = nameAttr;
				mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
				return true;
			}
		}
		else if (nameAttr == mColorset || (mColorset.empty() && isFirstSubset(node)))
		{
			mVariables["subset." + subsetAttr] = nameAttr;
			mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
			return true;
		}
	}
	else if (subsetAttr == "iconset")
	{
		std::string perSystemSetName = Settings::getInstance()->getString("subset." + mSystemThemeFolder + ".iconset");
		if (!perSystemSetName.empty())
		{
			if (nameAttr == perSystemSetName)
			{
				mVariables["subset." + subsetAttr] = nameAttr;
				mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
				return true;
			}
		}
		else if (nameAttr == mIconset || (mIconset.empty() && isFirstSubset(node)))
		{
			mVariables["subset." + subsetAttr] = nameAttr;
			mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
			return true;
		}
	}
	else if (subsetAttr == "menu")
	{
		if (nameAttr == mMenu || (mMenu.empty() && isFirstSubset(node)))
		{
			mVariables["subset." + subsetAttr] = nameAttr;
			mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
			return true;
		}
	}
	else if (subsetAttr == "systemview")
	{
		if (nameAttr == mSystemview || (mSystemview.empty() && isFirstSubset(node)))
		{
			mVariables["subset." + subsetAttr] = nameAttr;
			mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
			return true;
		}
	}
	else if (subsetAttr == "gamelistview")
	{
		std::string perSystemSetName = Settings::getInstance()->getString("subset." + mSystemThemeFolder + ".gamelistview");
		if (!perSystemSetName.empty())
		{
			if (nameAttr == perSystemSetName)
			{
				mVariables["subset." + subsetAttr] = nameAttr;
				mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
				return true;
			}
		}
		else if (nameAttr == mGamelistview || (mGamelistview.empty() && isFirstSubset(node)))
		{
			mVariables["subset." + subsetAttr] = nameAttr;
			mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
			return true;
		}
	}
	else
	{
		std::string perSystemSetName = Settings::getInstance()->getString("subset." + mSystemThemeFolder + "." + subsetAttr);
		if (!perSystemSetName.empty())
		{
			if (nameAttr == perSystemSetName)
			{
				mVariables["subset." + subsetAttr] = nameAttr;
				mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
				return true;
			}
		}
		else
		{
			std::string setID = Settings::getInstance()->getString("subset." + subsetAttr);
			if (nameAttr == setID || (setID.empty() && isFirstSubset(node)))
			{
				mVariables["subset." + subsetAttr] = nameAttr;
				mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
				return true;
			}
		}
	}

	return false;
}
