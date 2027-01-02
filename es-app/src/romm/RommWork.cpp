#include "romm/RommWork.h"

#include "es_rust_romm_library.h"

#ifdef __linux__
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace Romm
{
	void lowerThreadPriority()
	{
#ifdef __linux__
		// On Linux, the nice value is per thread when given a thread id
		setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), 10);
#endif
	}

	void setGameRunning(bool running)
	{
		es_romm_set_game_running(running);
	}
}   // namespace Romm
