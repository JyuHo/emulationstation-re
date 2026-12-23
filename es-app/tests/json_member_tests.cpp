// Unit tests of utils/JsonMember.h: answers of servers and files that are not as expected.
// Built with -DES_TESTS=ON, run with ctest.

// A wrong use of rapidjson stops the test, even in a release build
#include <cstdlib>
#define RAPIDJSON_ASSERT(x) ((x) ? static_cast<void>(0) : std::abort())

#include "utils/JsonMember.h"

#include <cstdio>
#include <string>

namespace Json = Utils::Json;

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, const char* file, int line)
	{
		if (!condition)
		{
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", file, line, expression);
			++failures;
		}
	}

#define CHECK(x) check((x), #x, __FILE__, __LINE__)

	// What is there is read as it is written
	void testExpected()
	{
		rapidjson::Document doc;
		doc.Parse(R"({"data":{"name":"Portal","year":2007},"list":["a","b"]})");

		const rapidjson::Value& data = Json::member(doc, "data");
		CHECK(Json::text(data, "name") == "Portal");
		CHECK(Json::member(data, "year").GetInt() == 2007);
		CHECK(Json::array(Json::member(doc, "list")).Size() == 2);
		CHECK(Json::object(data).MemberCount() == 2);
	}

	// Whatever the document is, reading it gives nothing instead of stopping the program
	void testUnexpected()
	{
		// Not JSON at all, another type at the top, then a wrong type at each level
		for (const char* json : { "", "<html>", "null", "true", "3", "1.5", "\"data\"", "[]", "[{}]", "{}", R"({"data":null})", R"({"data":[1]})", R"({"data":"text"})", R"({"data":{"name":4}})" })
		{
			rapidjson::Document doc;
			doc.Parse(json);

			const rapidjson::Value& data = Json::member(doc, "data");
			CHECK(Json::text(data, "name").empty());
			CHECK(Json::member(Json::member(data, "missing"), "deeper").IsNull());
			CHECK(Json::array(Json::member(data, "name")).Empty());
			CHECK(Json::object(Json::member(data, "name")).ObjectEmpty());
		}
	}
}   // namespace

int main()
{
	testExpected();
	testUnexpected();

	if (failures == 0)
		std::printf("JSON member tests passed\n");

	return failures == 0 ? 0 : 1;
}
