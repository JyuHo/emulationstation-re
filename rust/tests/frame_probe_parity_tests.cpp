// Compares the fingerprints of the frames in Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldFrameProbe.h"

#include <cstdio>
#include <iterator>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	int skipped = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	float number()
	{
		static const float NUMBERS[] = { 0.0f, -0.0f, 1.0f, 0.5f, 1280.0f, 1e-40f, 1e30f };
		return below(3) == 0 ? NUMBERS[below(std::size(NUMBERS))] : static_cast<float>(below(100000)) / 77.0f;
	}

	struct Step
	{
		uint32_t kind;
		uint64_t first;
		uint64_t second;
		std::vector<float> numbers;
		std::vector<EsVertex> vertices;
	};

	std::vector<Step> frame()
	{
		std::vector<Step> steps;
		for (int count = below(12); count > 0; --count)
		{
			Step step = { static_cast<uint32_t>(below(12)), generator(), static_cast<uint64_t>(generator()) << 32, {}, {} };
			for (int i = below(17); i > 0; --i)
				step.numbers.push_back(number());
			for (int i = below(9); i > 0; --i)
				step.vertices.push_back({ { number(), number(), number(), number() }, static_cast<uint32_t>(generator()), number(), number(), nullptr });
			steps.push_back(step);
		}
		return steps;
	}
}   // namespace

int main()
{
	EsFrameProbe now = { 0, 0, -1, false, false };
	std::vector<Step> steps;
	int current = 0;
	for (int i = 0; i < 200000; ++i)
	{
		// Often the same frame, or only one number that is not the same
		if (below(3) == 0)
			steps = frame();
		else if (below(4) == 0 && !steps.empty() && !steps.back().vertices.empty())
			steps.back().vertices.back().place[below(4)] = number();

		const bool hasChanged = below(10) == 0;
		const bool isUseful = OldFrameProbe::beginFrameProbe(hasChanged, current);
		check(isUseful == es_probe_begin(&now, hasChanged, current) && isUseful == now.isProbing, "start of the frame " + std::to_string(i));

		bool isDrawn = true;
		if (isUseful)
		{
			for (const auto& step : steps)
			{
				OldFrameProbe::hashOp(step.kind, step.first, step.second);
				es_probe_step(&now, step.kind, step.first, step.second);
				for (float value : step.numbers)
					OldFrameProbe::hashFloat(value);
				es_probe_numbers(&now, { step.numbers.data(), step.numbers.size() });
				OldFrameProbe::hashVertices(step.vertices.data(), static_cast<unsigned int>(step.vertices.size()));
				es_probe_vertices(&now, { step.vertices.data(), step.vertices.size() });
			}
			if (below(15) == 0)   // a shader that moves
				now.isNew = OldFrameProbe::probeDirty = true;

			const bool isLate = below(15) == 0;
			isDrawn = OldFrameProbe::endFrameProbe(isLate);
			check(isDrawn == es_probe_end(&now, isLate) && !now.isProbing && OldFrameProbe::presentedHash == now.shown, "end of the frame " + std::to_string(i));
		}
		if (isDrawn)
		{
			++current;
			if (below(20) != 0)   // or it is not a frame of the main loop
				OldFrameProbe::presentedFrame = now.shownFrame = current;
		}
		else
			++skipped;
		if (below(50) == 0)   // never seen, but only the same number is the last frame
			OldFrameProbe::presentedFrame = now.shownFrame = current + 1;
		else if (current != now.shownFrame && below(2) == 0)
			OldFrameProbe::presentedFrame = now.shownFrame = current;
	}
	check(skipped > 10000, "enough frames that are not drawn: " + std::to_string(skipped));

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
