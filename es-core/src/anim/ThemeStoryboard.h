#pragma once

#include "ThemeAnimation.h"
#include "utils/XmlNode.h"
#include "ThemeVariables.h"
#include <vector>

class ThemeStoryboard
{
  public:
	ThemeStoryboard()
	{
		repeatAt = 0;
		repeat = 1;
	}

	ThemeStoryboard(const ThemeStoryboard& src);

	~ThemeStoryboard();

	std::string eventName;
	int repeat;   // 0 = forever
	int repeatAt;

	std::vector<ThemeAnimation*> animations;

	bool fromXmlNode(const Utils::Xml::Node& root, const std::map<std::string, ThemeData::ElementPropertyType>& typeMap, const std::string& relativePath, const ThemeVariables& variables);
};
