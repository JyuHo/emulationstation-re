#include "romm/RommClient.h"

// The requests are sent in Rust: rust/es-utils/src/romm_server.rs.

#include "romm/RommConfig.h"
#include "romm/RommUrl.h"

#include "es_rust.h"
#include "romm/RommHost.h"
#include "utils/RustText.h"

#include <ctime>

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace Romm
{
	RommClient::RommClient(const std::string& baseUrl, const std::string& token, bool allowSelfSigned)
		: mBaseUrl(normalizeUrl(baseUrl)), mToken(token), mAllowSelfSigned(allowSelfSigned)
	{
	}

	RommClient::RommClient(const RommConfig& config)
		: RommClient(config.baseUrl(), config.token, config.allowSelfSigned)
	{
	}

	HttpResult RommClient::send(EsRommRequest request, const std::string& path, const std::atomic<bool>* cancel,
	    const std::function<void(int, long long)>& progress)
	{
		request.server = view(mBaseUrl);
		request.token = view(mToken);
		request.path = view(path);
		request.allowSelfSigned = mAllowSelfSigned;

		auto follow = [](void* follower, int32_t percent, int64_t bytes)
		{ (*static_cast<const std::function<void(int, long long)>*>(follower))(percent, bytes); };
		HttpResult result;
		auto set = [](void* out, const EsRommReply* reply)
		{ *static_cast<HttpResult*>(out) = { reply->status, text(reply->body), reply->isCancelled }; };
		auto* follower = const_cast<std::function<void(int, long long)>*>(&progress);
		es_romm_send(host(), &request, cancel, follower, progress != nullptr ? +follow : nullptr, &result, set);
		return result;
	}

	HttpResult RommClient::get(const std::string& pathAndQuery, const std::atomic<bool>* cancel, int timeoutSeconds, bool quietErrors)
	{
		EsRommRequest request{};
		request.timeout = timeoutSeconds;
		request.isQuiet = quietErrors;
		return send(request, pathAndQuery, cancel);
	}

	HttpResult RommClient::post(const std::string& path, const std::string& content, const std::string& contentType, const std::atomic<bool>* cancel, bool quietErrors)
	{
		EsRommRequest request{};
		request.content = view(content);
		request.contentType = view(contentType);
		request.isPosted = true;
		request.isQuiet = quietErrors;
		return send(request, path, cancel);
	}

	HttpResult RommClient::postJson(const std::string& path, const std::string& json, const std::atomic<bool>* cancel, bool quietErrors)
	{
		return post(path, json, "application/json", cancel, quietErrors);
	}

	HttpResult RommClient::postMultipart(const std::string& path, const std::string& body, const std::string& boundary, const std::atomic<bool>* cancel)
	{
		return post(path, body, "multipart/form-data; boundary=" + boundary, cancel, false);
	}

	HttpResult RommClient::download(const std::string& pathAndQuery, const std::string& destFile,
	    const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel)
	{
		EsRommRequest request{};
		request.file = view(destFile);
		return send(request, pathAndQuery, cancel, progress);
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

	std::string errorDetail(const HttpResult& result)
	{
		if (result.cancelled)
			return "cancelled";

		std::string error;
		es_romm_error(result.status, view(result.body), &error, append);
		return error;
	}
}   // namespace Romm
