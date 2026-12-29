#pragma once

// What PostProcessShaderComponent did before its logic was written in Rust, for the parity test.

#include <cstdint>
#include <map>
#include <string>

namespace OldPostProcessShader
{
	struct Property
	{
		enum class Type
		{
			String,
			Int,
			Float,
			Bool,
			Pair,
			Rect,
			Unknown
		};

		Type type = Type::String;
		std::string s;
	};

	struct Element
	{
		std::map<std::string, Property> properties;

		bool has(const std::string& name) const
		{
			return properties.find(name) != properties.cend();
		}

		const std::string& getString(const std::string& name) const
		{
			return properties.at(name).s;
		}
	};

	struct GetResult
	{
		bool handled = false;
		std::string value;
	};

	struct Component
	{
		std::string shaderPath;
		std::map<std::string, std::string> parameters;

		// PostProcessShaderComponent::applyTheme, after GuiComponent::applyTheme
		void applyTheme(const Element* elem)
		{
			if (elem == nullptr)
				return;

			if (elem->has("path"))
				shaderPath = elem->getString("path");

			for (const auto& prop : elem->properties)
			{
				if (prop.first == "pos" || prop.first == "path" || prop.first == "size" || prop.first == "zIndex" || prop.first == "visible")
					continue;

				if (prop.second.type != Property::Type::String)
					continue;

				parameters[prop.first] = prop.second.s;
			}
		}

		// Whether the component gives the property, or lets GuiComponent do it
		GetResult getProperty(const std::string& name) const
		{
			if (name == "path")
				return { true, shaderPath };
			else if (name != "pos" && name != "size" && name != "zIndex" && name != "visible")
			{
				auto it = parameters.find(name);
				if (it != parameters.cend())
					return { true, it->second };
			}
			return {};
		}

		// Whether the component takes the property, or lets GuiComponent do it
		bool setProperty(const std::string& name, const Property& value)
		{
			if (name == "path" && value.type == Property::Type::String)
				shaderPath = value.s;
			else if (name != "pos" && name != "size" && name != "zIndex" && name != "visible" && value.type == Property::Type::String)
				parameters[name] = value.s;
			else
				return false;
			return true;
		}

		enum class Action
		{
			Skip,
			Apply,
			CaptureWithTexture,
			CaptureWithoutTexture
		};

		struct Plan
		{
			Action action = Action::Skip;
			bool drawDebug = false;
		};

		static bool emptyClip(const float clip[4])
		{
			return clip[0] == 0 && clip[1] == 0 && clip[2] == 0 && clip[3] == 0;
		}

		// PostProcessShaderComponent::render, with what the renderer does replaced by its result
		Plan render(bool visible, bool onScreen, const float clip[4], bool launchTransition, bool debugImage, uint32_t rendererTexture) const
		{
			if (!visible || shaderPath.empty())
				return { Action::Skip, false };

			if (!onScreen)
				return { Action::Skip, false };

			const bool drawDebug = debugImage;
			if (!emptyClip(clip) && !launchTransition)
			{
				unsigned int textureId = (unsigned int)-1;
				// Renderer::postProcessShader only gives a texture when it has one
				if (rendererTexture != 0)
					textureId = rendererTexture;

				if (textureId != (unsigned int)-1)
					return { Action::CaptureWithTexture, drawDebug };
				return { Action::CaptureWithoutTexture, drawDebug };
			}
			return { Action::Apply, drawDebug };
		}
	};
}   // namespace OldPostProcessShader
