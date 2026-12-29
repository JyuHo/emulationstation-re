// Compares the screen shader component logic, now in Rust, with the C++ PostProcessShaderComponent it replaced
// (reference/OldPostProcessShader.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldPostProcessShader.h"

#include "es_rust_post_process_shader.h"
#include "utils/RustText.h"

#include <cstdint>
#include <cstdio>
#include <iterator>
#include <limits>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 12)
			printf("FAILED %s\n", what.c_str());
	}

	const std::vector<std::string> NAMES = {
		"path",
		"pos",
		"size",
		"zIndex",
		"visible",
		"x",
		"y",
		"w",
		"h",
		"strength",
		"blur",
		"tint",
		"shader.param",
		"",
		"\xc3\xa9",
		"\xff\xfe",
		std::string("a\0b", 3),
	};

	const std::vector<std::string> VALUES = {
		"",
		"0",
		"1.5",
		"0.5 0.5",
		"red",
		":/shaders/scanlines.glsl",
		"/themes/es/effect.glslp",
		"\xc3\xa9",
		"\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e",
		"\xff\xfe",
		std::string("a\0b", 3),
		"a longer value that goes on and on to check that nothing is cut",
	};

	const OldPostProcessShader::Property::Type TYPES[] = {
		OldPostProcessShader::Property::Type::String,
		OldPostProcessShader::Property::Type::Int,
		OldPostProcessShader::Property::Type::Float,
		OldPostProcessShader::Property::Type::Bool,
		OldPostProcessShader::Property::Type::Pair,
		OldPostProcessShader::Property::Type::Rect,
		OldPostProcessShader::Property::Type::Unknown,
	};

	std::string randomName(const OldPostProcessShader::Component& old)
	{
		if (!old.parameters.empty() && below(3) == 0)
		{
			auto it = old.parameters.begin();
			std::advance(it, below(static_cast<int>(old.parameters.size())));
			return it->first;
		}
		if (below(10) == 0)
		{
			std::string name;
			for (int i = 0, length = below(10); i < length; ++i)
				name.push_back(static_cast<char>(below(256)));
			return name;
		}
		return NAMES[below(static_cast<int>(NAMES.size()))];
	}

	void addParameter(void* out, EsText name, EsText value)
	{
		(*static_cast<std::map<std::string, std::string>*>(out))[Utils::RustText::text(name)] = Utils::RustText::text(value);
	}

	void compareState(const OldPostProcessShader::Component& old, EsPostProcessShader* now)
	{
		std::string path;
		es_post_process_shader_path(now, &path, Utils::RustText::append);
		check(path == old.shaderPath, "shader path");

		std::map<std::string, std::string> parameters;
		es_post_process_shader_parameters(now, &parameters, addParameter);
		check(parameters == old.parameters, "shader parameters");

		const OldPostProcessShader::GetResult expectedPath = old.getProperty("path");
		std::string pathProperty;
		const bool pathHandled = es_post_process_shader_get_property(now, Utils::RustText::view("path"), &pathProperty, Utils::RustText::append);
		check(pathHandled == expectedPath.handled && pathProperty == expectedPath.value, "path property");

		for (const auto& prop : old.parameters)
		{
			std::string value;
			const bool handled = es_post_process_shader_get_property(now, Utils::RustText::view(prop.first), &value, Utils::RustText::append);
			check(handled && value == prop.second, "parameter property");
		}
	}

	void randomTheme(OldPostProcessShader::Component& old, EsPostProcessShader* now)
	{
		if (below(20) == 0)
		{
			old.applyTheme(nullptr);
			return;
		}

		std::map<std::string, OldPostProcessShader::Property> properties;
		for (int i = 0, count = below(8); i < count; ++i)
		{
			OldPostProcessShader::Property property;
			property.type = TYPES[below(static_cast<int>(std::size(TYPES)))];
			property.s = VALUES[below(static_cast<int>(VALUES.size()))];
			properties[randomName(old)] = property;
		}

		OldPostProcessShader::Element element;
		element.properties = properties;
		old.applyTheme(&element);

		std::vector<EsPostProcessShaderProperty> list;
		list.reserve(properties.size());
		for (const auto& prop : properties)
			list.push_back({ Utils::RustText::view(prop.first), prop.second.type == OldPostProcessShader::Property::Type::String, Utils::RustText::view(prop.second.s) });
		es_post_process_shader_apply_theme(now, list.data(), list.size());
	}

	void randomGet(const OldPostProcessShader::Component& old, EsPostProcessShader* now)
	{
		const std::string name = randomName(old);
		const OldPostProcessShader::GetResult expected = old.getProperty(name);

		std::string value;
		const bool handled = es_post_process_shader_get_property(now, Utils::RustText::view(name), &value, Utils::RustText::append);
		check(handled == expected.handled, "get handled");
		if (expected.handled)
			check(value == expected.value, "get value");
		else
			check(value.empty(), "get left the value alone");
	}

	void randomSet(OldPostProcessShader::Component& old, EsPostProcessShader* now)
	{
		const std::string name = randomName(old);
		OldPostProcessShader::Property value;
		value.type = TYPES[below(static_cast<int>(std::size(TYPES)))];
		value.s = VALUES[below(static_cast<int>(VALUES.size()))];

		const bool expected = old.setProperty(name, value);
		const bool handled = es_post_process_shader_set_property(now, Utils::RustText::view(name), value.type == OldPostProcessShader::Property::Type::String, Utils::RustText::view(value.s));
		check(handled == expected, "set handled");
	}

	float randomClipValue()
	{
		static const float VALUES[] = { 0.0f, -0.0f, 1.0f, -2.5f, 320.0f, -128.0f };
		return VALUES[below(static_cast<int>(std::size(VALUES)))];
	}

	void compareRender(const OldPostProcessShader::Component& old, EsPostProcessShader* now)
	{
		const bool visible = yes();
		const bool onScreen = yes();
		const bool launchTransition = yes();
		const bool debugImage = yes();

		float clip[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		switch (below(7))
		{
		case 1:
			for (float& side : clip)
				side = -0.0f;
			break;
		case 2:
			clip[below(4)] = randomClipValue();
			break;
		case 3:
			for (float& side : clip)
				side = randomClipValue();
			break;
		case 4:
			clip[below(4)] = std::numeric_limits<float>::quiet_NaN();
			break;
		case 5:
			clip[below(4)] = std::numeric_limits<float>::infinity();
			break;
		default:
			break;
		}

		uint32_t rendererTexture = 0;
		switch (below(7))
		{
		case 0:
			rendererTexture = 0;
			break;
		case 1:
			rendererTexture = UINT32_MAX;
			break;
		case 2:
			rendererTexture = 1;
			break;
		case 3:
			rendererTexture = UINT32_MAX - 1;
			break;
		default:
			rendererTexture = static_cast<uint32_t>(generator());
			break;
		}

		const OldPostProcessShader::Component::Plan expected = old.render(visible, onScreen, clip, launchTransition, debugImage, rendererTexture);
		const bool active = es_post_process_shader_should_render(now, visible);
		check(active == (visible && !old.shaderPath.empty()), "should render");

		OldPostProcessShader::Component::Action action = OldPostProcessShader::Component::Action::Skip;
		bool drawDebug = false;
		if (active)
		{
			const EsPostProcessShaderPlan plan = es_post_process_shader_plan(now, onScreen, clip, launchTransition, debugImage);
			switch (plan.action)
			{
			case ES_POST_PROCESS_SHADER_SKIP:
				action = OldPostProcessShader::Component::Action::Skip;
				check(!plan.drawDebug, "no debug when skipped");
				break;
			case ES_POST_PROCESS_SHADER_APPLY:
				action = OldPostProcessShader::Component::Action::Apply;
				drawDebug = plan.drawDebug;
				break;
			case ES_POST_PROCESS_SHADER_CAPTURE:
			{
				drawDebug = plan.drawDebug;
				uint32_t textureId = static_cast<uint32_t>(-1);
				if (rendererTexture != 0)
					textureId = rendererTexture;
				const bool hasTexture = es_post_process_shader_has_texture(textureId);
				action = hasTexture ? OldPostProcessShader::Component::Action::CaptureWithTexture : OldPostProcessShader::Component::Action::CaptureWithoutTexture;
				break;
			}
			}
		}

		check(action == expected.action, "render action");
		check(drawDebug == expected.drawDebug, "render debug");
	}

	void oneCase()
	{
		OldPostProcessShader::Component old;
		EsPostProcessShader* const now = es_post_process_shader_new();

		for (int step = 0, steps = 1 + below(30); step < steps; ++step)
		{
			switch (below(10))
			{
			case 0:
			case 1:
			case 2:
				randomTheme(old, now);
				break;
			case 3:
			case 4:
				randomGet(old, now);
				break;
			case 5:
			case 6:
				randomSet(old, now);
				break;
			default:
				compareRender(old, now);
				break;
			}
			compareState(old, now);
		}

		compareRender(old, now);
		es_post_process_shader_free(now);
	}
}   // namespace

int main()
{
	for (int i = 0; i < 3000; ++i)
		oneCase();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
