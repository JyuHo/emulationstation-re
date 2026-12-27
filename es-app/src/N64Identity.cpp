#include "N64Identity.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <memory>
#include <mutex>

namespace
{
	std::mutex sMutex;

	// Only used with the mutex
	EsN64Library* library()
	{
		static const std::unique_ptr<EsN64Library, decltype(&es_n64_close)> sLibrary(es_n64_open(), es_n64_close);
		return sLibrary.get();
	}

	std::string read(EsN64Name kind, const std::string& path)
	{
		const std::lock_guard<std::mutex> lock(sMutex);
		std::string name;
		es_n64_name(library(), kind, Utils::RustText::view(path), &name, Utils::RustText::append);
		return name;
	}
}   // namespace

namespace N64Identity
{
	void setDatabaseDirectory(const std::string& directory)
	{
		const std::lock_guard<std::mutex> lock(sMutex);
		es_n64_set_folder(library(), Utils::RustText::view(directory));
	}

	std::string statePrefix(const std::string& romPath)
	{
		return read(ES_N64_NAME_STATE_PREFIX, romPath);
	}

	std::string stateName(const std::string& romPath)
	{
		return read(ES_N64_NAME_HEADER, romPath);
	}

	std::string goodName(const std::string& romPath)
	{
		return read(ES_N64_NAME_GOOD, romPath);
	}
}   // namespace N64Identity
