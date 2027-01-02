#include "romm/RommSync.h"

#include "es_rust.h"
#include "es_rust_romm_library.h"
#include "romm/RommHost.h"
#include "utils/RustText.h"

#include <atomic>

namespace Romm
{
	using Utils::RustText::append;
	using Utils::RustText::view;

	static std::atomic<Window*> sWindow{ nullptr };

	void RommSync::start(Window* window)
	{
		sWindow = window;
		es_romm_library_start(host());
	}

	void RommSync::stop()
	{
		es_romm_library_stop();
		sWindow = nullptr;
	}

	void RommSync::cancel()
	{
		es_romm_library_cancel();
	}

	bool RommSync::requestSync(bool /*full*/)
	{
		return es_romm_library_request(host());
	}

	bool RommSync::isRunning()
	{
		return es_romm_library_is_running();
	}

	std::string RommSync::getStatus()
	{
		std::string status;
		es_romm_library_status(&status, append);
		return status;
	}

	Window* RommSync::getWindow()
	{
		return sWindow;
	}

	std::string coverPath(const std::string& coverUrl)
	{
		std::string path;
		es_romm_media_path(view(coverUrl), &path, append);
		return path;
	}
}   // namespace Romm
