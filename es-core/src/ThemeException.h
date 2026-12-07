#pragma once
#ifndef ES_CORE_THEME_EXCEPTION_H
#define ES_CORE_THEME_EXCEPTION_H

#include <deque>
#include <exception>
#include <sstream>
#include <string>

// Exception thrown while parsing a theme. The message accumulates the theme
// file and every included file so the final error points at the source.
class ThemeException : public std::exception
{
  public:
	std::string msg;

	const char* what() const throw() override
	{
		return msg.c_str();
	}

	template <typename T>
	friend ThemeException& operator<<(ThemeException& e, T msg);   // NOLINT

	inline void setFiles(const std::deque<std::string>& deque)
	{
		*this << "from theme \"" << deque.front() << "\"\n";
		for (auto it = deque.cbegin() + 1; it != deque.cend(); it++)
			*this << "  (from included file \"" << (*it) << "\")\n";
		*this << "    ";
	}
};

template <typename T>
ThemeException& operator<<(ThemeException& e, T appendMsg)
{
	std::stringstream ss;
	ss << e.msg << appendMsg;
	e.msg = ss.str();
	return e;
}

#endif   // ES_CORE_THEME_EXCEPTION_H
