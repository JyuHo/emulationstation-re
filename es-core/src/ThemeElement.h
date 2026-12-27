#pragma once
#ifndef ES_CORE_THEME_ELEMENT_H
#define ES_CORE_THEME_ELEMENT_H

#include "math/Vector2f.h"
#include "math/Vector4f.h"

#include <map>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

class ThemeStoryboard;
struct EsThemeValue;

// One parsed theme element: a type, its properties and any nested children.
// The union keeps the common property types compact; the type tag selects the
// active member and get<T>() reads it without conversion.
// One parsed property of a theme element. The active union member is
// selected by type; get<T>() reads the matching member.
class ThemeElement
{
  public:
	ThemeElement()
	{
		extra = 0;
	}
	ThemeElement(const ThemeElement& src);
	~ThemeElement();

	int extra;
	std::string type;
	std::map<std::string, ThemeStoryboard*> mStoryBoards;

	std::vector<std::pair<std::string, ThemeElement>> children;

	struct Property
	{
	  public:
		enum PropertyType
		{
			String,
			Int,
			Float,
			Bool,
			Pair,
			Rect,

			Unknown
		};

		Property()
		{
			i = 0;
			type = PropertyType::String;
		};
		explicit Property(const EsThemeValue& value);   // of type Unknown without a value
		Property(const Vector2f& value)
		{
			v = value;
			type = PropertyType::Pair;
		};
		Property(const std::string& value)
		{
			s = value;
			type = PropertyType::String;
		};
		Property(const unsigned int& value)
		{
			i = value;
			type = PropertyType::Int;
		};
		Property(const double& value)
		{
			f = value;
			type = PropertyType::Float;
		};
		Property(const float& value)
		{
			f = value;
			type = PropertyType::Float;
		};
		Property(const bool& value)
		{
			b = value;
			type = PropertyType::Bool;
		};
		Property(const Vector4f& value)
		{
			r = value;
			v = Vector2f(value.x(), value.y());
			type = PropertyType::Rect;
		};

		void operator=(const Vector2f& value)
		{
			v = value;
			type = PropertyType::Pair;
		}
		void operator=(const std::string& value)
		{
			s = value;
			type = PropertyType::String;
		}
		void operator=(const unsigned int& value)
		{
			i = value;
			type = PropertyType::Int;
		}
		void operator=(const double& value)
		{
			f = value;
			type = PropertyType::Float;
		}
		void operator=(const float& value)
		{
			f = value;
			type = PropertyType::Float;
		}
		void operator=(const bool& value)
		{
			b = value;
			type = PropertyType::Bool;
		}
		void operator=(const Vector4f& value)
		{
			r = value;
			v = Vector2f(value.x(), value.y());
			type = PropertyType::Rect;
		}

		union
		{
			double f = 0.0;   // widest member first, so every constructor leaves the union initialized
			unsigned int i;
			bool b;
		};

		std::string s;
		Vector2f v;
		Vector4f r;
		PropertyType type;
	};

	std::unordered_map<std::string, Property> properties;

	template <typename T, typename std::enable_if<std::is_same<T, float>::value, int>::type = 0>
	const T get(const std::string& prop) const
	{
		return static_cast<float>(properties.at(prop).f);
	}

	template <typename T, typename std::enable_if<std::is_same<T, double>::value, int>::type = 0>
	const T get(const std::string& prop) const
	{
		return properties.at(prop).f;
	}

	template <typename T, typename std::enable_if<std::is_same<T, std::string>::value, int>::type = 0>
	const T get(const std::string& prop) const
	{
		return properties.at(prop).s;
	}

	template <typename T, typename std::enable_if<std::is_same<T, bool>::value, int>::type = 0>
	const T get(const std::string& prop) const
	{
		return properties.at(prop).b;
	}

	template <typename T, typename std::enable_if<std::is_same<T, Vector2f>::value, int>::type = 0>
	const T get(const std::string& prop) const
	{
		return properties.at(prop).v;
	}

	template <typename T, typename std::enable_if<std::is_same<T, Vector4f>::value, int>::type = 0>
	const T get(const std::string& prop) const
	{
		return properties.at(prop).r;
	}

	template <typename T, typename std::enable_if<std::is_same<T, unsigned int>::value, int>::type = 0>
	const T get(const std::string& prop) const
	{
		return properties.at(prop).i;
	}

	inline bool has(const std::string& prop) const
	{
		return (properties.find(prop) != properties.cend());
	}
};

#endif   // ES_CORE_THEME_ELEMENT_H
