// The functions that the threads post to the interface. Built with -DES_TESTS=ON, run with ctest.

#include "PostedFunctions.h"

#include <cstdio>
#include <string>
#include <thread>
#include <vector>

namespace
{
	int failures = 0;

	void check(const std::string& expected, const std::string& found)
	{
		if (expected != found)
		{
			++failures;
			printf("FAILED \"%s\" instead of \"%s\"\n", found.c_str(), expected.c_str());
		}
	}
}   // namespace

int main()
{
	PostedFunctions posted;
	std::string done;
	const int page = 0, other = 0;
	const auto write = [&done](char letter)
	{ return [&done, letter]
	  { done += letter; }; };

	posted.add(write('a'), nullptr);
	posted.add([&]
	    { done += 'b'; posted.forget(&page); posted.add(write('f'), nullptr); }, &other);   // it deletes the page
	posted.add(write('c'), &page);
	posted.add(write('d'), &other);
	posted.run();
	check("abd", done);
	posted.run();
	check("abdf", done);

	posted.add(write('g'), &page);
	posted.forget(&page);
	posted.forget(nullptr);
	posted.run();
	check("abdf", done);

	done.clear();
	std::vector<std::thread> threads;
	for (int i = 0; i < 4; ++i)
		threads.emplace_back([&]
		    {
			for (int k = 0; k < 1000; ++k)
				posted.add(write('x'), nullptr); });
	for (int i = 0; i < 100; ++i)
		posted.run();
	for (auto& thread : threads)
		thread.join();
	posted.run();
	check(std::string(4000, 'x'), done);

	if (failures == 0)
		printf("OK\n");
	return failures == 0 ? 0 : 1;
}
