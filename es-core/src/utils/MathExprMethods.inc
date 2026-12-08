
// File / Path
{ { "exists", 1 }, [](const Args& args)
	{ return Utils::FileSystem::exists(removeStringQuotes(args[0])) ? "1" : "0"; } },
    { { "isdirectory", 1 }, [](const Args& args)
	    { return Utils::FileSystem::isDirectory(removeStringQuotes(args[0])) ? "1" : "0"; } },
    { { "getextension", 1 }, [](const Args& args)
	    { return addStringQuotes(Utils::String::toLower(Utils::FileSystem::getExtension(removeStringQuotes(args[0])))); } },
    { { "filename", 1 }, [](const Args& args)
	    { return addStringQuotes(Utils::FileSystem::getFileName(removeStringQuotes(args[0]))); } },
    { { "stem", 1 }, [](const Args& args)
	    { return addStringQuotes(Utils::FileSystem::getStem(removeStringQuotes(args[0]))); } },
    { { "directory", 1 }, [](const Args& args)
	    { return addStringQuotes(Utils::FileSystem::getParent(removeStringQuotes(args[0]))); } },
    { { "filesize", 1 }, [](const Args& args)
	    { return std::to_string(Utils::FileSystem::getFileSize(removeStringQuotes(args[0]))); } },
    { { "filesizekb", 1 }, [](const Args& args)
	    { return addStringQuotes(Utils::FileSystem::kiloBytesToString(Utils::FileSystem::getFileSize(removeStringQuotes(args[0])) / 1024)); } },
    { { "filesizemb", 1 }, [](const Args& args)
	    { return addStringQuotes(Utils::FileSystem::megaBytesToString(Utils::FileSystem::getFileSize(removeStringQuotes(args[0])) / 1024 / 1024)); } },
    { { "firstfile", -1 }, [](const Args& args)
	    { return firstFile(args); } },

    // String
    { { "empty", 1 }, [](const Args& args)
	    { return removeStringQuotes(args[0]).empty() ? "1" : "0"; } },
    { { "lower", 1 }, [](const Args& args)
	    { return Utils::String::toLower(args[0]); } },
    { { "upper", 1 }, [](const Args& args)
	    { return Utils::String::toUpper(args[0]); } },
    { { "trim", 1 }, [](const Args& args)
	    { return addStringQuotes(Utils::String::trim(removeStringQuotes(args[0]))); } },
    { { "proper", 1 }, [](const Args& args)
	    { return addStringQuotes(Utils::String::proper(removeStringQuotes(args[0]))); } },
    { { "tointeger", 1 }, [](const Args& args)
	    { return removeStringQuotes(args[0]); } },
    { { "toboolean", 1 }, [](const Args& args)
	    { return Utils::String::toBoolean(removeStringQuotes(args[0])) ? "1" : "0"; } },
    { { "translate", 1 }, [](const Args& args)
	    { return addStringQuotes(_(removeStringQuotes(args[0]).c_str())); } },
    { { "contains", 2 }, [](const Args& args)
	    { return removeStringQuotes(args[0]).find(removeStringQuotes(args[1])) != std::string::npos ? "1" : "0"; } },
    { { "startswith", 2 }, [](const Args& args)
	    { return Utils::String::startsWith(removeStringQuotes(args[0]), removeStringQuotes(args[1])) ? "1" : "0"; } },
    { { "endswith", 2 }, [](const Args& args)
	    { return Utils::String::endsWith(removeStringQuotes(args[0]), removeStringQuotes(args[1])) ? "1" : "0"; } },

    { { "inlist", 2 }, [](const Args& args)
	    {
	        auto list = Utils::String::split(Utils::String::toUpper(removeStringQuotes(args[0])), ',', true);
	        return (std::find(list.cbegin(), list.cend(), Utils::String::toUpper(removeStringQuotes(args[1]))) != list.cend()) ? "1" : "0";
	    } },

    { { "translatelist", 1 }, [](const Args& args)
	    {
	        Utils::String::stringVector ret;
	        auto list = Utils::String::split(Utils::String::toUpper(removeStringQuotes(args[0])), ',', true);
	        for (auto item : list)
		        ret.push_back(_(removeStringQuotes(args[0]).c_str()));

	        return addStringQuotes(Utils::String::join(ret, ","));
	    } },

    // Math
    { { "min", 2 }, [](const Args& args)
	    { return std::to_string(Math::min(Utils::String::toFloat(removeStringQuotes(args[0])), Utils::String::toFloat(removeStringQuotes(args[1])))); } },
    { { "max", 2 }, [](const Args& args)
	    { return std::to_string(Math::max(Utils::String::toFloat(removeStringQuotes(args[0])), Utils::String::toFloat(removeStringQuotes(args[1])))); } },
    { { "clamp", 3 }, [](const Args& args)
	    { return std::to_string(Math::clamp(Utils::String::toFloat(removeStringQuotes(args[0])), Utils::String::toFloat(removeStringQuotes(args[1])), Utils::String::toFloat(removeStringQuotes(args[2])))); } },
    { { "tostring", 1 }, [](const Args& args)
	    { return addStringQuotes(args[0]); } },

    // Misc
    { { "default", 1 }, [](const Args& args)
	    { auto dataAsString = removeStringQuotes(args[0]);
														 return addStringQuotes(dataAsString.empty() ? _("Unknown") : dataAsString == "0" ? _("None") : dataAsString); } },
    { { "year", 1 }, [](const Args& args)
	    { auto time = Utils::Time::stringToTime(removeStringQuotes(args[0]), "%Y%m%d");
														 return addStringQuotes(time <= 0 ? "" : Utils::Time::timeToString(time, "%Y")); } },
    { { "month", 1 }, [](const Args& args)
	    { auto time = Utils::Time::stringToTime(removeStringQuotes(args[0]), "%Y%m%d");
														 return addStringQuotes(time <= 0 ? "" : Utils::Time::timeToString(time, "%m")); } },
    { { "day", 1 }, [](const Args& args)
	    { auto time = Utils::Time::stringToTime(removeStringQuotes(args[0]), "%Y%m%d");
														 return addStringQuotes(time <= 0 ? "" : Utils::Time::timeToString(time, "%d")); } },
    { { "elapsed", 1 }, [](const Args& args)
	    { auto time = Utils::Time::stringToTime(removeStringQuotes(args[0]), "%Y%m%dT%H%M%S");
														 return addStringQuotes(time <= 0 ? "" : Utils::Time::getElapsedSinceString(time)); } },
    { { "date", 1 }, [](const Args& args)
	    { auto time = Utils::Time::stringToTime(removeStringQuotes(args[0]), "%Y%m%d");
														 return addStringQuotes(time <= 0 ? "" : Utils::Time::timeToString(time, Utils::Time::getSystemDateFormat())); } },
    { { "time", 1 }, [](const Args& args)
	    { auto time = Utils::Time::stringToTime(removeStringQuotes(args[0]), "%Y%m%dT%H%M%S");
														 return addStringQuotes(time <= 0 ? "" : Utils::Time::timeToString(time, Settings::ClockMode12() ? "%I:%M %p" : "%H:%M")); } },
    { { "expandseconds", 1 }, [](const Args& args)
	    { auto seconds = Utils::String::toInteger(removeStringQuotes(args[0])); 
														 return addStringQuotes(seconds == 0 ? "" : Utils::Time::secondsToString(seconds)); } },
    { { "formatseconds", 1 }, [](const Args& args)
	    { auto seconds = Utils::String::toInteger(removeStringQuotes(args[0]));
														 return addStringQuotes(seconds == 0 ? "" : Utils::Time::secondsToString(seconds, true)); } },
