// Compares the synchronization of the saves with RomM in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldRommSync.h"

#include "es_rust.h"
#include "utils/RustTexts.h"

#include <cstdio>
#include <random>

namespace
{
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	std::string name()
	{
		static const char* const PIECES[] = { "battery", "state-1", "Mario", " (Europe)", ".srm", "\"", "\\", "\n", "\t", "\x01", "\xC3\xA9", "/", "snes9x" };
		std::string text;
		for (int count = below(4); count > 0; --count)
			text += PIECES[below(13)];
		return text;
	}

	// Every case
	void steps()
	{
		for (const std::string action : { "no_op", "conflict", "upload", "download", "delete", "", "other", "Upload" })
			for (const std::string slot : { "", "battery", "state-1" })
				for (int policy = 0; policy < 3; ++policy)
					for (int i = 0; i < 4; ++i)
					{
						const int old = OldRommSync::step(action, slot, static_cast<OldRommSync::ConflictPolicy>(policy), i & 1, i & 2);
						const int now = es_romm_sync_step(view(action), view(slot), static_cast<uint8_t>(policy), i & 1, i & 2);
						check(old == now, "step " + action + " in " + slot + ", policy " + std::to_string(policy) + ", case " + std::to_string(i) + ": " + std::to_string(old) + " " + std::to_string(now));
					}
	}

	void requests()
	{
		const std::string device = name();
		std::vector<OldRommSync::Job> jobs;
		std::vector<std::vector<OldRommSync::Ref>> refs;
		std::vector<int32_t> games;
		std::vector<std::string> emulators;
		for (int count = below(6); count > 0; --count)
		{
			jobs.push_back({ below(30) - 2 });
			games.push_back(jobs.back().romId);
			emulators.push_back(name());
			emulators.push_back(name());
			refs.emplace_back();
			for (int saves = below(4); saves > 0; --saves)
				refs.back().push_back({ name(), name(), name(), name(), name(), static_cast<long long>(generator()) * below(9) });
		}

		std::vector<EsRommLocalSave> saves;
		for (size_t i = 0; i < jobs.size(); ++i)
			for (const auto& ref : refs[i])
				saves.push_back({ jobs[i].romId, view(ref.fileName), view(ref.slot), view(ref.emulator), view(ref.hash), view(ref.updatedAt), ref.size });

		const auto names = Utils::RustText::views(emulators);
		std::string now;
		es_romm_sync_request(view(device), { saves.data(), saves.size() }, { games.data(), games.size() }, { names.data(), names.size() }, &now, Utils::RustText::append);
		const std::string old = OldRommSync::request(device, jobs, refs, { games.begin(), games.end() }, { emulators.begin(), emulators.end() });
		check(old == now, "request\n" + old + "\n" + now);
	}
}   // namespace

int main()
{
	steps();
	for (int i = 0; i < 50000; ++i)
		requests();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
