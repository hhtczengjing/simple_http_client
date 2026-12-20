#include "http_operation.h"

#include "simple_http_client/curl_http_request.h"
#include "http_callback_dispatcher.h"
#include "http_trans_thread.h"

#include <curl/curl.h>

#include <cctype>
#include <climits>
#include <functional>
#include <sstream>
#include <utility>

namespace simple_http_client {

std::map<std::string, std::string> ParseRawResponseHeaders(
    const std::string& raw_headers) {
    std::map<std::string, std::string> headers;
    std::istringstream stream(raw_headers);
    std::string line;

    while (std::getline(stream, line)) {
        while (!line.empty() &&
               (line.back() == '\r' || line.back() == '\n')) {
            line.pop_back();
        }
        if (line.rfind("HTTP/", 0) == 0) {
            headers.clear();
            continue;
        }

        const size_t colon = line.find(':');
        if (colon == std::string::npos || colon == 0)
            continue;

        size_t name_begin = 0;
        size_t name_end = colon;
        while (name_begin < name_end &&
               (line[name_begin] == ' ' || line[name_begin] == '\t')) {
            ++name_begin;
        }
        while (name_end > name_begin &&
               (line[name_end - 1] == ' ' || line[name_end - 1] == '\t')) {
            --name_end;
        }

        size_t value_begin = colon + 1;
        while (value_begin < line.size() &&
               (line[value_begin] == ' ' || line[value_begin] == '\t')) {
            ++value_begin;
        }
        size_t value_end = line.size();
        while (value_end > value_begin &&
               (line[value_end - 1] == ' ' ||
                line[value_end - 1] == '\t')) {
            --value_end;
        }

        if (name_end > name_begin) {
            headers[line.substr(name_begin, name_end - name_begin)] =
                line.substr(value_begin, value_end - value_begin);
        }
    }
    return headers;
}

std::string EncodeFormRequestBody(
    const std::map<std::string, std::string>& params) {
    CURL* curl = curl_easy_init();
    if (curl == nullptr)
        return {};

    auto encode = [curl](const std::string& value) {
        if (value.size() > static_cast<size_t>(INT_MAX))
            return std::string();
        char* escaped = curl_easy_escape(
            curl, value.c_str(), static_cast<int>(value.size()));
        if (escaped == nullptr)
            return std::string();
        std::string result(escaped);
        curl_free(escaped);
        return result;
    };

    std::ostringstream output;
    bool first = true;
    for (const auto& param : params) {
        if (!first)
            output << '&';
        first = false;
        output << encode(param.first) << '=' << encode(param.second);
    }

    curl_easy_cleanup(curl);
    return output.str();
}

void CompleteHttpOperation(
    const std::shared_ptr<HttpOperationState>& state,
    const std::shared_ptr<std::string>& content,
    bool succeeded,
    int code) {
    if (!state)
        return;

    HttpResponse response;
    std::function<void(const HttpResponse&)> callback;
    std::shared_ptr<net::CurlHttpRequest> request;

    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (state->completed)
            return;
        state->completed = true;
        request = state->request;

        if (content)
            response.body = *content;

        int status = request ? request->http_status() : 0;
        if (status < 100 || status > 599)
            status = 0;
        if (succeeded && status == 0 && code >= 100 && code <= 599)
            status = code;
        response.status_code = status;

        if (request)
            response.headers = ParseRawResponseHeaders(request->response_head());

        if (!succeeded) {
            CURLcode curl_code =
                request ? request->curl_result() : CURL_LAST;
            if ((curl_code == CURLE_OK || curl_code == CURL_LAST) &&
                code > 0 && code < CURL_LAST) {
                curl_code = static_cast<CURLcode>(code);
            }
            if (curl_code != CURLE_OK && curl_code != CURL_LAST) {
                response.error_message = curl_easy_strerror(curl_code);
            } else {
                response.error_message = "HTTP request failed";
            }
        }

        state->response = response;
        callback = state->callback;
    }

    state->cv.notify_all();

    if (!callback)
        return;

    auto dispatcher = net::HttpTransThread::GetInstance().callback_dispatcher();
    if (!dispatcher)
        return;

    dispatcher->Post(std::bind(
        [](const std::function<void(const HttpResponse&)>& cb,
           const HttpResponse& resp) {
            try {
                cb(resp);
            } catch (...) {
                // User exceptions must not escape the callback thread.
            }
        },
        std::move(callback),
        std::move(response)));
}

} // namespace simple_http_client
