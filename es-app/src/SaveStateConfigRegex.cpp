#include "SaveStateConfigFile.h"
#include "SaveStateConfigTokens.h"

#include <cstdlib>
#include <regex>
#include <string>

static std::string escapeRegex(const std::string& text)
{
	std::string result;
	for (char c : text)
	{
		if (std::string("\\^$.|?*+()[]{}").find(c) != std::string::npos)
			result += '\\';
		result += c;
	}
	return result;
}

// A pattern is literal text with {{token}} placeholders. Literal text is
// escaped so a file name containing a dot or a bracket cannot change the
// expression; an unknown token is kept literally, as the old layouts did.
static std::regex buildStateRegex(const std::string& pattern)
{
	std::string result = "^";
	size_t pos = 0;

	while (pos < pattern.size())
	{
		const size_t start = pattern.find("{{", pos);
		if (start == std::string::npos)
		{
			result += escapeRegex(pattern.substr(pos));
			break;
		}

		result += escapeRegex(pattern.substr(pos, start - pos));

		const size_t end = pattern.find("}}", start + 2);
		if (end == std::string::npos)
		{
			result += escapeRegex(pattern.substr(start));
			break;
		}

		const std::string token = pattern.substr(start + 2, end - start - 2);
		const std::string regex = stateTokenPattern(token);
		result += regex.empty() ? escapeRegex(pattern.substr(start, end + 2 - start)) : regex;

		pos = end + 2;
	}

	result.push_back('$');
	return std::regex(result);
}

void SaveStateConfig::SetupRegEx()
{
	if (!this->file.empty())
		this->slotFileRegEx = buildStateRegex(this->file);

	if (autosave && !autosave_file.empty())
		this->autoFileRegEx = buildStateRegex(autosave_file);
}
