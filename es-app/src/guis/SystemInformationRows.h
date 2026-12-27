#pragma once
#ifndef ES_APP_GUIS_SYSTEM_INFORMATION_ROWS_H
#define ES_APP_GUIS_SYSTEM_INFORMATION_ROWS_H

#include <string>
#include <utility>
#include <vector>

// The rows of the page of the information that describe the computer: a name to translate, and its value
namespace SystemInformationRows
{
	std::vector<std::pair<std::string, std::string>> read();
}

#endif   // ES_APP_GUIS_SYSTEM_INFORMATION_ROWS_H
