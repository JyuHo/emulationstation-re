#include "MameNames.h"

#include "utils/StringUtil.h"

// Game-type classification helpers. Arcade ROMs use the per-ROM flags parsed by
// MameNames; non-arcade systems are matched against the GamesDB lists, first by
// exact indexed name and then by the historical partial-name fallback.
// A game may be listed in several control-type sets, so each predicate only
// answers for its own type and the caller decides which one wins. The indexed
// name drops punctuation, parentheses and brackets so "Time Crisis (US, 1998)"
// matches the GamesDB id "timecrisis".
namespace
{
	bool hasFlag(const ArcadeRomType& a, ArcadeRomType b)
	{
		unsigned ai = static_cast<unsigned>(a);
		unsigned bi = static_cast<unsigned>(b);
		return (ai & bi) == bi;
	}
}   // namespace

std::string MameNames::getRealName(const std::string& _mameName)
{
	auto it = mArcadeRoms.find(_mameName);
	if (it != mArcadeRoms.cend() && !it->second.displayName.empty())
		return it->second.displayName;

	return _mameName;

}   // getRealName

const bool MameNames::isBiosOrDevice(const std::string& _biosName)
{
	auto it = mArcadeRoms.find(_biosName);
	if (it != mArcadeRoms.cend())
		return hasFlag(it->second.type, ArcadeRomType::BIOS) || hasFlag(it->second.type, ArcadeRomType::DEVICE);

	return false;
}

const bool MameNames::isVertical(const std::string& _nameName)
{
	auto it = mArcadeRoms.find(_nameName);
	if (it != mArcadeRoms.cend())
		return hasFlag(it->second.type, ArcadeRomType::VERTICAL);

	return false;
}

// Parent set of a MAME clone (cloneof in arcaderoms.xml), empty for a parent set
std::string MameNames::getCloneOf(const std::string& _romName)
{
	auto it = mArcadeRoms.find(_romName);
	return it != mArcadeRoms.cend() ? it->second.cloneOf : "";
}

static std::string getIndexedName(const std::string& name)
{
	std::string result;

	bool inpar = false;
	bool inblock = false;

	for (auto c : Utils::String::toLower(name))
	{
		if ((!inpar && !inblock && (c >= 'a' && c <= 'z')) || (c >= '0' && c <= '9'))
			result += c;
		else if (c == '(')
			inpar = true;
		else if (c == ')')
			inpar = false;
		else if (c == '[')
			inblock = true;
		else if (c == ']')
			inblock = false;
	}

	return result;
}

bool MameNames::matchesGameType(const std::string& name, const std::string& systemName,
    const std::unordered_map<std::string, std::unordered_set<std::string>>& classificationGames) const
{
	const std::string indexedName = getIndexedName(name);
	const auto allIt = mNonArcadeGames.find(systemName);
	const auto typeIt = classificationGames.find(systemName);

	// If this name exactly identifies a game in GamesDB, use only that game's
	// classification. Do not let a shorter ID match it as a substring.
	if (allIt != mNonArcadeGames.cend() && allIt->second.find(indexedName) != allIt->second.cend())
		return typeIt != classificationGames.cend() && typeIt->second.find(indexedName) != typeIt->second.cend();

	// Preserve the historical partial-name fallback for games not listed in GamesDB.
	if (typeIt == classificationGames.cend())
		return false;

	for (const auto& gameId : typeIt->second)
		if (indexedName.find(gameId) != std::string::npos)
			return true;

	return false;
}

const bool MameNames::isLightgun(const std::string& _nameName, const std::string& systemName, bool isArcade)
{
	if (isArcade)
	{
		auto it = mArcadeRoms.find(_nameName);
		if (it != mArcadeRoms.cend())
			return hasFlag(it->second.type, ArcadeRomType::LIGHTGUN);

		// if none is found : test on non normed names (aka triforce, teknoparrot)
	}

	return matchesGameType(_nameName, systemName, mNonArcadeGunGames);
}

const bool MameNames::isWheel(const std::string& _nameName, const std::string& systemName, bool isArcade)
{
	if (isArcade)
	{
		auto it = mArcadeRoms.find(_nameName);
		if (it != mArcadeRoms.cend())
			return hasFlag(it->second.type, ArcadeRomType::WHEEL);

		// if none is found : test on non normed names (aka triforce, teknoparrot)
	}

	return matchesGameType(_nameName, systemName, mNonArcadeWheelGames);
}

const bool MameNames::isTrackball(const std::string& _nameName, const std::string& systemName, bool isArcade)
{
	if (isArcade)
	{
		auto it = mArcadeRoms.find(_nameName);
		if (it != mArcadeRoms.cend())
			return hasFlag(it->second.type, ArcadeRomType::TRACKBALL);

		// if none is found : test on non normed names (aka triforce, teknoparrot)
	}

	return matchesGameType(_nameName, systemName, mNonArcadeTrackballGames);
}

const bool MameNames::isSpinner(const std::string& _nameName, const std::string& systemName, bool isArcade)
{
	if (isArcade)
	{
		auto it = mArcadeRoms.find(_nameName);
		if (it != mArcadeRoms.cend())
			return hasFlag(it->second.type, ArcadeRomType::SPINNER);

		// if none is found : test on non normed names (aka triforce, teknoparrot)
	}

	return matchesGameType(_nameName, systemName, mNonArcadeSpinnerGames);
}
