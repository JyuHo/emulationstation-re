#pragma once

#include "es_rust_downloads.h"
#include "utils/RustText.h"

#include <fstream>
#include <map>
#include <string>
#include <vector>

// The requests of the tests: answers that are known, and what was asked. An address that is not known fails.
class FakeWeb
{
  public:
	std::map<std::string, std::string> answers;
	std::string error = "not found";
	std::vector<EsMoved> moves;   // of each download
	std::vector<std::string> asked;
	std::vector<std::string> logged;

	EsWeb web()
	{
		return { this, read, save, log };
	}

  private:
	static FakeWeb& self(void* context)
	{
		return *static_cast<FakeWeb*>(context);
	}

	static void give(const std::string& content, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(content.data()), content.size());
	}

	static bool read(void* context, EsText address, void* out, EsAppend append) noexcept
	{
		FakeWeb& web = self(context);
		web.asked.push_back(Utils::RustText::text(address));
		const auto answer = web.answers.find(web.asked.back());
		const bool isKnown = answer != web.answers.cend();
		give(isKnown ? answer->second : web.error, out, append);
		return isKnown;
	}

	static bool save(void* context, EsText address, EsText file, void* follower, EsFollow follow, void* error, EsAppend append) noexcept
	{
		FakeWeb& web = self(context);
		web.asked.push_back(Utils::RustText::text(address) + " > " + Utils::RustText::text(file));
		for (const EsMoved& moved : web.moves)
			follow(follower, moved);
		const auto answer = web.answers.find(Utils::RustText::text(address));
		const bool isKnown = answer != web.answers.cend();
		if (isKnown)
			std::ofstream(Utils::RustText::text(file), std::ios::binary) << answer->second;
		else
			give(web.error, error, append);
		return isKnown;
	}

	static void log(void* context, EsWebLevel, EsText text) noexcept
	{
		self(context).logged.push_back(Utils::RustText::text(text));
	}
};
