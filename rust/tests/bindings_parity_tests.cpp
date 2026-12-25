// Compares what the components of the themes show, computed in Rust through BindingObjects, with the C++ code it
// replaced (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_theme.h"
#include "reference/OldBindings.h"
#include "BindingObjects.h"
#include "Log.h"
#include "Settings.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <chrono>
#include <cstdio>
#include <random>
#include <stdexcept>

// What the functions of the expressions need from the rest of ES. Both sides call the same functions.
bool Settings::_ClockMode12 = false;
LogLevel Log::mReportingLevel = LogError;
bool Log::mEnabled = false;

Log::Log(LogLevel level) : mLevel(level) {}
Log::~Log() {}

std::ostringstream& Log::stream()
{
	static std::ostringstream none;
	return none;
}

bool Utils::FileSystem::exists(const std::string& _path, bool)
{
	return _path.size() % 2 == 1;
}

bool Utils::FileSystem::isDirectory(const std::string& _path)
{
	return _path.empty();
}

unsigned long long Utils::FileSystem::getFileSize(const std::string& _path)
{
	return _path.size() * 1000000ULL;
}

std::string Utils::FileSystem::kiloBytesToString(unsigned long size)
{
	return std::to_string(size) + " KB";
}

std::string Utils::FileSystem::megaBytesToString(unsigned long size)
{
	return std::to_string(size) + " MB";
}

namespace
{
	int failures = 0;

	std::mt19937 generator(20261224);   // always the same data, so a failure can be reproduced

	template <typename T>
	T pick(const std::vector<T>& list)
	{
		return list[generator() % list.size()];
	}

	// A game, a system... whose properties all depend on their name
	class Object : public IBindable
	{
	public:
		Object(const std::string& type, IBindable* parent) : mType(type), mParent(parent) {}

		BindableProperty getProperty(const std::string& name) override
		{
			static const std::vector<std::string> texts = { "", "0", "1", "Zelda", "The \"Best\" of", "{game:name}", "{system:name}", " a b ", "Pokémon", "12", "FF0000FF", "a:b}", "${x}" };
			static const std::vector<double> numbers = { 0, 0.5, 1, -2.25, 1e9, 4294967295.0 };
			const size_t choice = name.size() + (name.empty() ? 0 : name[0]) + mType.size() + seed;
			if (name == "system" || name == "parent")
				return BindableProperty(mParent);
			if (name.starts_with("text") || name == "name")
				return texts[choice % texts.size()];
			if (name.starts_with("path"))
				return BindableProperty(texts[choice % texts.size()], BindablePropertyType::Path);
			if (name.starts_with("int"))
				return static_cast<int>(choice % 5) - 1;
			if (name.starts_with("float"))
				return numbers[choice % numbers.size()];
			if (name.starts_with("bool"))
				return choice % 2 == 0;
			return BindableProperty::Null;
		}

		std::string getBindableTypeName() override { return mType; }
		IBindable* getBindableParent() override { return mParent; }

		static inline size_t seed = 0;

	private:
		std::string mType;
		IBindable* mParent;
	};

	Object global("global", nullptr);
	Object settings("settings", nullptr);
	Object family("collection", nullptr);
	Object console("system", &family);
	Object game("game", &console);
	Object grid("grid", &game);

	std::string makeVariable()
	{
		static const std::vector<std::string> types = { "game", "game", "game", "system", "system", "binding", "collection", "grid", "global", "settings", "other", "" };
		static const std::vector<std::string> names = { "name", "text", "text1", "path", "path22", "int", "int1", "int22", "float", "float1", "bool", "bool1", "none", "system", "parent", "system:name", "system:parent:text1", "parent:int", "name:text", ":", "", "system:", ":bool" };
		return "{" + pick(types) + (generator() % 15 == 0 ? "" : ":") + pick(names) + (generator() % 25 == 0 ? "" : "}");
	}

	std::string makeExpression(int depth = 0)
	{
		static const std::vector<std::string> constants = { "0", "1", "2.5", "\"a\"", "\"\"", "red", "#FF0000", "FFFFFFFF", "true", " ", "text", "}", "{", "\"", "-1", "80000000" };
		static const std::vector<std::string> operators = { " + ", "+", " == ", " != ", " && ", " || ", " > ", " * ", " - ", " / ", " : ", " " };
		static const std::vector<std::string> functions = { "exists(", "!exists(", "upper(", "empty(", "!empty(", "tostring(", "(", "!", "nothing(" };
		switch (generator() % (depth > 3 ? 4 : 9))
		{
		case 0:
		case 1:
		case 2:
			return makeVariable();
		case 3:
			return pick(constants);
		case 4:
		case 5:
			return makeExpression(depth + 1) + pick(operators) + makeExpression(depth + 1);
		case 6:
			return makeExpression(depth + 1) + " ? " + makeExpression(depth + 1) + " : " + makeExpression(depth + 1);
		case 7:
			return makeExpression(depth + 1) + pick<std::string>({ ".empty()", ".upper()", ".tostring()", ".x()" });
		default:
			return pick(functions) + makeExpression(depth + 1) + (generator() % 12 == 0 ? "" : ")");
		}
	}

	void fail(const char* what, const std::string& expression, const std::string& expected, const std::string& found)
	{
		if (++failures <= 20)
			std::fprintf(stderr, "%s of \"%s\": expected \"%s\", found \"%s\"\n", what, expression.c_str(), expected.c_str(), found.c_str());
	}

	std::string describe(const OldBindings::Result& result)
	{
		return result.text + "|" + result.error + "|" + std::to_string(result.integer) + "|" + std::to_string(result.number) + "|" + (result.isTrue ? "1" : "0");
	}

	std::string evaluate(auto&& function)
	{
		try
		{
			return function();
		}
		catch (const std::exception& e)
		{
			return std::string("error: ") + e.what();
		}
	}

	void compare(const std::string& expression, IBindable* shown, bool fillsBlanks)
	{
		using namespace Utils::RustText;

		const EsBinder binder = makeBinder(shown, fillsBlanks);
		const std::string property = pick<std::string>({ "text", "color", "glowColor", "visible" });
		for (EsBoundKind kind : { ES_BOUND_TEXT, ES_BOUND_INTEGER, ES_BOUND_NUMBER, ES_BOUND_BOOL })
		{
			OldBindings::Result found;
			const EsBound bound = es_binding_value(&binder, view(property), kind, view(expression), &found.text, &found.error, append);
			found.integer = static_cast<unsigned int>(bound.integer);
			found.number = bound.number;
			found.isTrue = bound.isTrue;

			const std::string expected = describe(OldBindings::value(property, kind, expression, shown, fillsBlanks));
			if (expected != describe(found))
				fail("value", expression, expected, describe(found));
		}

		const bool isEnabled = OldBindings::isEnabled(expression, shown, fillsBlanks);
		if (isEnabled != es_binding_is_enabled(&binder, view(expression)))
			fail("state", expression, isEnabled ? "on" : "off", isEnabled ? "off" : "on");

		const std::string expected = evaluate([&]
		    { return OldBindings::evaluateBindableExpression(expression, shown); });
		const std::string found = evaluate([&]
		    {
			const EsBinder without = makeBinder(shown, false);
			std::string result;
			if (!es_binding_text(&without, view(expression), &result, append))
				throw std::domain_error(result);
			return result; });
		if (expected != found)
			fail("text", expression, expected, found);
	}
}   // namespace

BindableProperty BindableProperty::Null;

IBindable* getGlobalBinding()
{
	return &global;
}

IBindable* getSettingsBinding()
{
	return &settings;
}

int main(int argc, char** argv)
{
	const std::vector<std::string> real = {
		"{system:fullName}+({system:text}.empty()?\"\":\" (\"+{system:text}+\")\")", "{game:bool} ? 1 : 0.2", "!exists({system:path})",
		"{binding:int} ${GamesFavs}  |  {binding:int1} ${NumberPlayed}", "{game:text}   //   {game:text1}   //   {game:name}", "{game:bool} ? FF0000FF : FFFFFFFF"
	};
	const std::vector<IBindable*> shown = { &game, &game, &console, &grid, nullptr };
	const int count = argc > 1 ? std::stoi(argv[1]) : 40000;
	for (int i = 0; i < count; i++)
	{
		Object::seed = generator() % 1000;
		compare(i % 50 == 0 ? pick(real) : makeExpression(), pick(shown), i % 3 == 0);
	}

	if (failures == 0)
		std::printf("bindings parity tests passed (%d expressions)\n", count);
	else
		std::fprintf(stderr, "%d differences\n", failures);
	return failures == 0 ? 0 : 1;
}
