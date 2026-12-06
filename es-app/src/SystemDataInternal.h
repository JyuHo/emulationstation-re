#pragma once

#include "SystemData.h"

#include <functional>
#include <map>
#include <string>

extern std::map<std::string, std::function<BindableProperty(SystemData*)>> properties;
