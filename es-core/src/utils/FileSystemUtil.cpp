#define _FILE_OFFSET_BITS 64

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/ZipFile.h"
#include "utils/md5.h"
#include "utils/Platform.h"

#include "Settings.h"
#include <sys/stat.h>
#include <string.h>
#include <algorithm>
#include <set>
#include <shared_mutex>
#include <thread>

#include <dirent.h>
#include <unistd.h>
#include <mutex>

#include <fstream>
#include <sstream>
#include <unordered_map>
#include <optional>
#include <climits>

#include "Paths.h"

namespace Utils
{
	namespace FileSystem
	{
		// Methods

	}   // namespace FileSystem
}   // namespace Utils
