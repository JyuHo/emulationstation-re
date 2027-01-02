#include "romm/RommHostLibrary.h"

#include "LocaleES.h"
#include "Window.h"
#include "es_rust.h"
#include "romm/RommConfig.h"
#include "romm/RommMediaCache.h"
#include "romm/RommSync.h"
#include "utils/RustText.h"

#include <ctime>

using Utils::RustText::text;

// Rust copies the text during the call
void RommHostLibrary::give(const std::string& value, void* out, EsAppend append)
{
	append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
}

void RommHostLibrary::translate(EsText message, void* out, EsAppend append) noexcept
{
	give(_(text(message).c_str()), out, append);
}

// The pages can only be changed by their own thread. There are none yet at the start of ES
void RommHostLibrary::notify(EsText message) noexcept
{
	if (Window* window = Romm::RommSync::getWindow())
		window->postToUiThread([window, shown = text(message)]
		    { window->displayNotificationMessage(shown); });
}

void RommHostLibrary::cacheFolder(void* out, EsAppend append) noexcept
{
	give(Romm::getCacheRoot(), out, append);
}

// For the medias that are kept: they leave room for the games
bool RommHostLibrary::space(EsText folder, EsRommDisk* disk) noexcept
{
	unsigned long long total = 0;
	unsigned long long available = 0;
	if (!Romm::diskSpace(text(folder), total, available))
		return false;
	*disk = { total, available };
	return true;
}

// For the last synchronization, and for the saves that are put aside
void RommHostLibrary::localTime(void* out, EsAppend append) noexcept
{
	const time_t now = time(nullptr);
	struct tm local;
	localtime_r(&now, &local);
	char date[32];
	strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", &local);
	give(date, out, append);
}
