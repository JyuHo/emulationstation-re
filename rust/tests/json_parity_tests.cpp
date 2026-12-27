// Compares Utils::Json, in Rust, with rapidjson on made-up texts, right or damaged. Built with -DES_TESTS=ON, run with
// ctest.

#include "utils/JsonDocument.h"

#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <random>
#include <rapidjson/document.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>
#include <string>

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	std::string randomBlank()
	{
		return pick({ "", "", "", " ", "\n", "\r\n\t" });
	}

	std::string randomNumber()
	{
		if (generator() % 2 == 0)
			return pick({ "0", "-0", "1", "-17", "2147483647", "2147483648", "-2147483648", "-2147483649", "4294967295", "9223372036854775807",
			    "9223372036854775808", "-9223372036854775808", "-9223372036854775809", "18446744073709551615", "18446744073709551616" });
		return pick({ "0.5", "-1.25", "1e3", "1E-3", "3.0", "1e400", "-1e400", "1e-400", "01", "1.", "1.e2", "-", "+1", ".5", "1e", "1e+", "100000000000000000000000", "0.1" });
	}

	std::string randomText()
	{
		std::string text;
		for (size_t count = generator() % 4; count > 0; --count)
			text += pick({ "a", "key", " ", "\xC3\xA9", "\xFF", "\\\"", "\\\\", "\\/", "\\b\\f\\n\\r\\t", "\\u00e9", "\\u0041", "\\uD83D\\uDE00", "\\u001f", "/", "\x7F" });
		if (generator() % 60 == 0)
			text += pick({ "\\x", "\\u12G4", "\\u1", "\n", "\x01", "\\" });
		return "\"" + text + "\"";
	}

	std::string randomValue(int depth)
	{
		const size_t kind = generator() % (depth > 4 ? 4 : 8);
		if (kind == 0)
			return randomNumber();
		if (kind <= 2)
			return randomText();
		if (kind == 3)
			return pick({ "true", "false", "null", "true", "false", "null", "True", "nul" });

		std::string text;
		for (size_t count = generator() % 5; count > 0; --count)
		{
			text += randomBlank();
			if (kind < 6)
				text += randomText() + randomBlank() + ":" + randomBlank();
			text += randomValue(depth + 1) + randomBlank() + (count > 1 ? "," : "");
		}
		return kind < 6 ? "{" + randomBlank() + text + "}" : "[" + randomBlank() + text + "]";
	}

	std::string randomDocument()
	{
		std::string text = randomBlank() + randomValue(0) + randomBlank();
		if (generator() % 8 == 0)
			text.erase(generator() % text.size(), 1 + generator() % 3);
		else if (generator() % 10 == 0)
			text.insert(generator() % text.size(), pick({ ",", "]", "}", "\"", ":", "1", "\\", " " }));
		return text;
	}

	bool isAlmost(double a, double b)
	{
		return a == b || std::abs(a - b) <= std::abs(b) * 1e-15;   // rapidjson does not give the closest number
	}

	void compare(const Utils::Json::Value& value, const rapidjson::Value& old, const std::string& text)
	{
		CHECK(value.exists() && value.isNull() == old.IsNull() && value.isBool() == old.IsBool(), text);
		CHECK(value.isInteger() == old.IsInt64() && value.isNumber() == old.IsNumber() && value.isText() == old.IsString(), text);
		CHECK(value.isArray() == old.IsArray() && value.isObject() == old.IsObject(), text);
		if (old.IsBool())
			CHECK(value.boolean() == old.GetBool(), text);
		if (old.IsInt64())
			CHECK(value.integer() == old.GetInt64(), text);
		if (old.IsNumber())
			CHECK(isAlmost(value.number(), old.GetDouble()), text);
		if (old.IsString())
			CHECK(value.text() == std::string(old.GetString(), old.GetStringLength()), text);

		const auto children = value.children();
		CHECK(children.size() == (old.IsArray() ? old.Size() : old.IsObject() ? old.MemberCount() : 0), text);
		if (failures > 0)
			return;
		if (old.IsArray())
			for (rapidjson::SizeType i = 0; i < old.Size(); ++i)
				compare(children[i], old[i], text);
		if (!old.IsObject())
			return;

		size_t i = 0;
		for (auto it = old.MemberBegin(); it != old.MemberEnd(); ++it, ++i)
		{
			const std::string name(it->name.GetString(), it->name.GetStringLength());
			CHECK(children[i].name() == name, text);
			compare(children[i], it->value, text);
			compare(value[name], old.FindMember(it->name)->value, text);   // the first one with this name
		}
		CHECK(!value["missing"].exists() && !value["missing"]["child"].exists(), text);
	}

	bool hasFloat(const rapidjson::Value& value)
	{
		if (value.IsArray())
			for (const auto& item : value.GetArray())
				if (hasFloat(item))
					return true;
		if (value.IsObject())
			for (const auto& member : value.GetObject())
				if (hasFloat(member.value))
					return true;
		return value.IsDouble();
	}

	template <typename Writer>
	std::string write(const rapidjson::Document& document, int indentation)
	{
		rapidjson::StringBuffer buffer;
		Writer writer(buffer);
		if constexpr (requires { writer.SetIndent(' ', 2); })
			writer.SetIndent(' ', static_cast<unsigned>(indentation));
		document.Accept(writer);
		return std::string(buffer.GetString(), buffer.GetSize());
	}

	size_t compareDocuments(const std::string& text)
	{
		rapidjson::Document old;
		old.Parse(text.c_str());
		Utils::Json::Document document;
		std::string error;
		const bool isRight = document.parse(text, error);
		// half of a letter is replaced, where rapidjson refuses the text or gives a wrong one
		if (document.toString().find("\xEF\xBF\xBD") != std::string::npos)
			return 0;

		CHECK(isRight == !old.HasParseError(), text);
		CHECK(isRight == error.empty(), text);
		if (!isRight || old.HasParseError())
			return 0;

		compare(document.root(), old, text);
		if (!hasFloat(old))
		{
			CHECK(document.toString() == write<rapidjson::Writer<rapidjson::StringBuffer>>(old, 0), text);
			CHECK(document.toString(2) == write<rapidjson::PrettyWriter<rapidjson::StringBuffer>>(old, 2), text);
			CHECK(document.toString(4) == write<rapidjson::PrettyWriter<rapidjson::StringBuffer>>(old, 4), text);
		}
		return 1;
	}

	void compareFloats()
	{
		for (const char* number : { "0.0", "-0.0", "1.5", "3.0", "0.1", "1e20", "1e21", "1.25e30", "0.000001", "0.0000015", "1e-7", "-2.5e-9", "123456.789", "1e300", "5e-324" })
		{
			rapidjson::Document old;
			old.Parse(number);
			Utils::Json::Document document;
			CHECK(document.parse(number), number);
			CHECK(document.toString() == write<rapidjson::Writer<rapidjson::StringBuffer>>(old, 0), number);
		}
	}
}   // namespace

int main()
{
	size_t right = 0;
	const size_t count = 60000;
	for (size_t i = 0; i < count; ++i)
		right += compareDocuments(randomDocument());
	CHECK(right > count / 4 && right < count * 9 / 10, std::to_string(right));   // both kinds are tested
	compareFloats();

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
