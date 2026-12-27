// The rules are in Rust: rust/es-utils/src/http_access.rs
#include "HttpFileAccess.h"

#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::view;

namespace HttpFileAccess
{
	bool resolvePath(const std::string& rootPath, const std::string& relativePath, std::string& resolved, bool mustExist)
	{
		std::string path;
		if (!es_http_resolve_path(view(rootPath), view(relativePath), mustExist, &path, Utils::RustText::append))
			return false;

		resolved = path;
		return true;
	}

	Access check(const std::string& remoteAddr, const std::string& hostHeader, const std::string& authorizationHeader, const std::string& password)
	{
		return static_cast<Access>(es_http_access(view(remoteAddr), view(hostHeader), view(authorizationHeader), view(password)));
	}
}   // namespace HttpFileAccess
