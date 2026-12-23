#include "anim/ThemeStoryboardParser.h"

// The simple and text value parsers live in their own units; this dispatcher
// only chooses between them and reports a property type it cannot animate.
ThemeAnimation* createSimpleStoryboardAnimation(ThemeData::ElementPropertyType type, const Utils::Xml::Node& node,
    const ThemeVariables& variables);
ThemeAnimation* createTextStoryboardAnimation(ThemeData::ElementPropertyType type, const Utils::Xml::Node& node,
    const std::string& relativePath, const ThemeVariables& variables);

ThemeAnimation* createStoryboardAnimation(ThemeData::ElementPropertyType type, const Utils::Xml::Node& node,
    const std::string& relativePath, const ThemeVariables& variables)
{
	if (type == ThemeData::ElementPropertyType::PATH || type == ThemeData::ElementPropertyType::STRING)
		return createTextStoryboardAnimation(type, node, relativePath, variables);

	return createSimpleStoryboardAnimation(type, node, variables);
}
