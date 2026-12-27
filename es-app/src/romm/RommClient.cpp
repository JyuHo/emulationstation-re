#include "romm/RommClient.h"

// The client of a RomM server. A cancel flag aborts a transfer without leaving a partial file behind. The certificate is
// checked, unless the user allowed a self-signed one. The answers are accepted compressed, the games never are. The
// addresses, the forms and how long to wait are in Rust: rust/es-utils/src/romm_client.rs.

#include "romm/RommConfig.h"
#include "romm/RommUrl.h"

#include "HttpReq.h"
#include "Log.h"
#include "es_rust_romm_client.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <thread>

using Utils::RustText::append;
using Utils::RustText::view;

namespace Romm
{
	static const int API_TIMEOUT_SECONDS = 120;        // whole request
	static const int DOWNLOAD_STALL_SECONDS = 60;      // no byte received for that long

	static int64_t milliseconds()
	{
		return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	RommClient::RommClient(const std::string& baseUrl, const std::string& token, bool allowSelfSigned)
		: mBaseUrl(normalizeUrl(baseUrl)), mToken(token), mAllowSelfSigned(allowSelfSigned)
	{
	}

	RommClient::RommClient(const RommConfig& config)
		: RommClient(config.baseUrl(), config.token, config.allowSelfSigned)
	{
	}

	std::string RommClient::url(const std::string& pathAndQuery) const
	{
		std::string address;
		es_romm_address(view(mBaseUrl), view(pathAndQuery), &address, append);
		return address;
	}

	HttpResult RommClient::get(const std::string& pathAndQuery, const std::atomic<bool>* cancel, int timeoutSeconds, bool quietErrors)
	{
		return perform(pathAndQuery, nullptr, "", nullptr, cancel, timeoutSeconds > 0 ? timeoutSeconds : API_TIMEOUT_SECONDS, false, quietErrors);
	}

	HttpResult RommClient::postMultipart(const std::string& path, const std::string& body, const std::string& boundary, const std::atomic<bool>* cancel)
	{
		return perform(path, &body, "", nullptr, cancel, API_TIMEOUT_SECONDS, false, false, "multipart/form-data; boundary=" + boundary);
	}

	MultipartBody::MultipartBody()
	{
		static std::atomic<unsigned> counter(0);
		mBoundary = "----es-romm-" + std::to_string((unsigned long long)time(nullptr)) + "-" + std::to_string(++counter);
	}

	void MultipartBody::addField(const std::string& name, const std::string& value, const std::string& contentType)
	{
		es_romm_form_field(view(mBoundary), view(name), view(value), view(contentType), &mBody, append);
	}

	void MultipartBody::addFile(const std::string& name, const std::string& fileName, const std::string& content)
	{
		es_romm_form_file(view(mBoundary), view(name), view(fileName), view(content), &mBody, append);
	}

	std::string MultipartBody::finish()
	{
		return mBody + "--" + mBoundary + "--\r\n";
	}

	HttpResult RommClient::postJson(const std::string& path, const std::string& json, const std::atomic<bool>* cancel, bool quietErrors)
	{
		return perform(path, &json, "", nullptr, cancel, API_TIMEOUT_SECONDS, false, quietErrors);
	}

	HttpResult RommClient::download(const std::string& pathAndQuery, const std::string& destFile,
		const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel)
	{
		auto start = std::chrono::steady_clock::now();
		HttpResult result = perform(pathAndQuery, nullptr, destFile, progress, cancel, DOWNLOAD_STALL_SECONDS, true);

		// Games (not media): size, time and speed, to compare with other tools
		long long size = result.ok() ? (long long)Utils::FileSystem::getFileSize(destFile) : 0;
		if (size >= 1024 * 1024)
		{
			double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
			char line[160];
			snprintf(line, sizeof(line), "%.1f MB in %.1f s (%.1f MB/s)", size / 1e6, seconds, seconds > 0 ? size / 1e6 / seconds : 0.0);
			LOG(LogInfo) << "RomM: downloaded " << Utils::FileSystem::getFileName(destFile) << ": " << line;
		}

		return result;
	}

	HttpResult RommClient::perform(const std::string& pathAndQuery, const std::string* postData, const std::string& outputFile,
		const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel, int timeoutSeconds, bool stallTimeout, bool quietErrors,
		const std::string& contentType)
	{
		HttpResult result;

		HttpReqOptions options;
		options.useCookieManager = false;
		options.outputFilename = outputFile;
		options.verifySsl = Utils::String::startsWith(Utils::String::toLower(mBaseUrl), "https://") && !mAllowSelfSigned;
		options.acceptCompressed = outputFile.empty(); // API responses only, never rom files
		options.quietErrors = quietErrors;
		options.customHeaders.push_back("Accept: application/json");

		if (!mToken.empty())
			options.customHeaders.push_back("Authorization: Bearer " + mToken);

		if (postData != nullptr)
		{
			options.customHeaders.push_back("Content-Type: " + contentType);
			// HttpReq only switches to POST when there is data: an empty JSON object is still valid JSON
			options.dataToPost = postData->empty() ? std::string("{}") : *postData;
		}

		std::string fullUrl = url(pathAndQuery);
		std::unique_ptr<HttpReq> req(new HttpReq(fullUrl, &options));

		const bool hasPosition = progress != nullptr || stallTimeout;
		EsRommWatch watch = es_romm_watch(milliseconds(), timeoutSeconds, stallTimeout);

		while (req->status() == HttpReq::REQ_IN_PROGRESS)
		{
			result.cancelled = cancel != nullptr && cancel->load();
			if (result.cancelled)
			{
				result.status = -1;
				result.body = "cancelled";
				return result;   // deleting the request aborts the transfer and removes the temporary file
			}

			const int64_t position = hasPosition ? req->getPosition() : -1;
			switch (es_romm_look(&watch, milliseconds(), position))
			{
			case EsRommLook::TooLong:
				LOG(LogWarning) << "RomM: request timed out " << fullUrl;
				result.status = -1;
				result.body = "timeout";
				return result;
			case EsRommLook::Moved:
				// Data only moves when status() runs, and over HTTPS one call reads a part of what is waiting:
				// asks again at once while the transfer moves
				if (progress != nullptr)
					progress(req->getPercent(), std::max<int64_t>(position, 0));
				break;
			case EsRommLook::Still:
				std::this_thread::sleep_for(std::chrono::milliseconds(2));
				break;
			}
		}

		result.status = (int)req->status();

		if (result.ok())
			result.body = outputFile.empty() ? req->getContent() : "";
		else
		{
			result.body = req->getErrorMsg();
			if (quietErrors)
			{
				LOG(LogDebug) << "RomM: " << fullUrl << " -> " << result.status << " " << result.body.substr(0, 300);
			}
			else
			{
				LOG(LogWarning) << "RomM: " << fullUrl << " -> " << result.status << " " << result.body.substr(0, 300);
			}
		}

		return result;
	}

	std::string errorDetail(const HttpResult& result)
	{
		if (result.cancelled)
			return "cancelled";

		std::string error;
		es_romm_error(result.status, view(result.body), &error, append);
		return error;
	}
}
