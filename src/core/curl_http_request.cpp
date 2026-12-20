// Copyright (c) 2013, NetEase Inc. All rights reserved.
//
// wrt(guangguang)
// 2013/9/25
//
// Making http requests using Curl on a MessageLoop based thread

#include "simple_http_client/curl_http_request.h"
#include "internal/file_util.h"

#include <chrono>
#include <codecvt>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <locale>
#include <utility>

#ifndef _WIN32
#include <sys/types.h>
#endif

// Windows-specific headers
#if defined(_WIN32) || defined(_WIN64)
#include <shlobj.h>
#endif

// Simple logging macros to replace nbase logging
#define LOG_ERR(msg) std::cerr << "ERROR: " << msg
#define LOG_WAR(msg) std::cerr << "WARN: " << msg
#define LOG_INFO(msg) std::cout << "INFO: " << msg
#define LOG_DEB(msg) std::cout << "DEBUG: " << msg

namespace {

#ifdef _WIN32
typedef std::wstring NativeFilePath;
#else
typedef std::string NativeFilePath;
#endif

NativeFilePath ToFileSystemPath(const std::wstring& path)
{
#ifdef _WIN32
	return path;
#else
	std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
	return converter.to_bytes(path);
#endif
}

std::string FilePathForLog(const NativeFilePath& path)
{
#ifdef _WIN32
	if (path.empty()) {
		return std::string();
	}
	const int length = WideCharToMultiByte(
		CP_UTF8, 0, path.c_str(), static_cast<int>(path.size()),
		nullptr, 0, nullptr, nullptr);
	if (length <= 0) {
		return std::string("<unrepresentable path>");
	}
	std::string result(static_cast<size_t>(length), '\0');
	if (WideCharToMultiByte(
			CP_UTF8, 0, path.c_str(), static_cast<int>(path.size()),
			&result[0], length, nullptr, nullptr) <= 0) {
		return std::string("<unrepresentable path>");
	}
	return result;
#else
	return path;
#endif
}

void EnsureParentDirectory(const NativeFilePath& path)
{
	(void)simple_http_client::internal::EnsureParentDirectories(path);
}

FILE* OpenBinaryFile(const NativeFilePath& path,
					 const char* posix_mode,
					 const wchar_t* windows_mode)
{
#ifdef _WIN32
	(void)posix_mode;
	FILE* file = nullptr;
	if (_wfopen_s(&file, path.c_str(), windows_mode) != 0)
		return nullptr;
	return file;
#else
	(void)windows_mode;
	return fopen(path.c_str(), posix_mode);
#endif
}

} // namespace


namespace net
{
	CurlHttpRequest::~CurlHttpRequest()
	{
		if (on_release_callback_ != nullptr)
			on_release_callback_();
	}
size_t CurlHttpRequest::WriteHeader(void* ptr,
	size_t size,
	size_t count,
	void* param)
{
	try {
		if (ptr == nullptr || param == nullptr)
			return 0;
		if (size != 0 && count > static_cast<size_t>(-1) / size)
			return 0;

		const size_t bytes_to_store = size * count;
		CurlHttpRequest *request = static_cast<CurlHttpRequest *>(param);
		auto* bytes = static_cast<const char*>(ptr);
		if (bytes_to_store > 0)
		{
			// curl supplies a byte count; the buffer is not necessarily
			// NUL-terminated.
			request->rsp_head_.append(bytes, bytes_to_store);
			if (bytes[bytes_to_store - 1] != '\n')
				request->rsp_head_.append("\r\n");
		}

		if (bytes_to_store >= 5 && memcmp(bytes, "HTTP/", 5) == 0)
		{
			request->response_code_ = 0;
			const std::string status_line(bytes, bytes_to_store);
			const size_t first_space = status_line.find(' ');
			if (first_space != std::string::npos) {
				const size_t second_space =
					status_line.find(' ', first_space + 1);
				if (second_space != std::string::npos &&
					second_space > first_space + 1) {
					const std::string code = status_line.substr(
						first_space + 1,
						second_space - first_space - 1);
					request->response_code_ = atoi(code.c_str());
				}
			}
		}
		return bytes_to_store;
	} catch (...) {
		return 0;
	}
}
const std::string& CurlHttpRequest::response_head() const
{
	return rsp_head_;
}
size_t CurlHttpRequest::WriteOSFile(void* ptr,
									size_t size,
									size_t count,
									void* param)
{
	size_t bytes_to_write = size * count;
	CurlHttpRequest *request = static_cast<CurlHttpRequest *>(param);

	// This function may be called with zero bytes data if the transferred file
	// is empty.
	if (bytes_to_write == 0) {
		LOG_WAR(L"zero byte recieved");
		return 0;
	}

	if (!request->OpenFileForWrite()) {
		return 0;
	}

	size_t bytes_written =
		fwrite(ptr, 1, bytes_to_write, request->file_handle_.get());
	if (bytes_written != bytes_to_write) {
		LOG_ERR(L"Write file error");
		return 0; // on error
	}
	return bytes_written;
}


size_t CurlHttpRequest::WriteOSFileRange( void *ptr, size_t size, size_t count, void *param )
{
	size_t bytes_to_write = size * count; 
	CurlHttpRequest *request = static_cast<CurlHttpRequest *>(param);

	// This function may be called with zero bytes data if the transferred file
	// is empty.
	if (bytes_to_write == 0) {
		LOG_WAR(L"zero byte recieved");
		return 0;
	}
	
	// to make sure the temp_file_handle and cfg_file_handle is valid
	if (!request->OpenFileForRangeWrite()) {
		return 0;
	}

	// write recived data to temp file
	size_t bytes_written = fwrite(ptr, 1, bytes_to_write, request->file_handle_.get());
	if (bytes_written != bytes_to_write) {
		LOG_ERR(L"Write temp file error");
		return 0; // on error
	}
	if(fflush(request->file_handle_.get()) != 0)
	{
		LOG_ERR(L"Flush temp file error");
		return 0; 
	}
	request->range_start_ += static_cast<long long>(bytes_to_write);

	// to record position
	size_t bytes_cfg_written = request->WriteCfgFile();
	if(bytes_cfg_written == 0){
		LOG_ERR(L"Write cfg file error");
	}

	return bytes_written;
}

size_t CurlHttpRequest::WriteMemory(void* ptr,
									size_t size,
									size_t count,
									void* param)
{
	try {
		if (ptr == nullptr || param == nullptr)
			return 0;
		if (size != 0 && count > static_cast<size_t>(-1) / size)
			return 0;

		const size_t bytes_to_store = size * count;
		CurlHttpRequest *request = static_cast<CurlHttpRequest *>(param);
		if (!request->content_)
			return 0;
		request->content_->append(static_cast<char *>(ptr), bytes_to_store);
		return bytes_to_store;
	} catch (...) {
		return 0;
	}
}

int CurlHttpRequest::ProgressCB(
	void *clientp, double dltotal, double dlnow, double ultotal, double ulnow)
{
	CurlHttpRequest *request = static_cast<CurlHttpRequest *>(clientp);
	request->NotifyProgress(dltotal, dlnow, ultotal, ulnow);
	return 0;
}

CurlHttpRequest::CurlHttpRequest(const std::string &url,
								 const wchar_t *download_file_path,
								 const CompletionCallback &file_callback,
								 const ProgressCallback &progress_callback,
								 const SpeedCallback &speed_callback,
								 const TransferCallback &transfer_callback,
								 bool post) :
	CurlHttpRequestBase(url, post), memory_(false),
	range_start_(-1), response_code_(0), content_(new std::string),
	file_callback_(file_callback), progress_callback_(progress_callback),
	speed_callback_(speed_callback), transfer_callback_(transfer_callback),
	download_old_(0.0), upload_old_(0.0),
	download_size_(0.0),	upload_size_(0.0),	download_speed_(0.0),	upload_speed_(0.0),
	on_release_callback_(nullptr)
{
	//	DCHECK(download_file_path != nullptr);
	if (download_file_path != nullptr)
		download_file_path_ = download_file_path;
	callback_message_loop_ = nullptr;
}

CurlHttpRequest::CurlHttpRequest( const std::string &url,
								  const wchar_t *download_file_path,
								  long long range_start,
								  const CompletionCallback &file_callback,
								  const ProgressCallback &progress_callback,
								  const SpeedCallback &speed_callback,
								  const TransferCallback &transfer_callback,
								  bool post) :
	CurlHttpRequestBase(url, post), memory_(false),
	range_start_(range_start), response_code_(0), content_(new std::string),
	file_callback_(file_callback), progress_callback_(progress_callback),
	speed_callback_(speed_callback), transfer_callback_(transfer_callback),
	download_old_(0.0), upload_old_(0.0),
	download_size_(0.0), upload_size_(0.0), download_speed_(0.0), upload_speed_(0.0),
	on_release_callback_(nullptr)
{
	if(range_start_ < 0) {
		range_start_ = 0;
	}

	//	DCHECK(download_file_path != nullptr);
	if (download_file_path != nullptr)
		download_file_path_ = download_file_path;
	callback_message_loop_ = nullptr;
}

CurlHttpRequest::CurlHttpRequest(const std::string &url,
								 const ContentCallback &content_callback,
								 const ProgressCallback &progress_callback,
								 const SpeedCallback &speed_callback,
								 const TransferCallback &transfer_callback,
								 bool post) :
	CurlHttpRequestBase(url, post), memory_(true),
	range_start_(-1), response_code_(0), content_(new std::string),
	content_callback_(content_callback), progress_callback_(progress_callback),
	speed_callback_(speed_callback), transfer_callback_(transfer_callback),
	download_old_(0.0), upload_old_(0.0),
	download_size_(0.0), upload_size_(0.0), download_speed_(0.0), upload_speed_(0.0),
	on_release_callback_(nullptr)
{
	callback_message_loop_ = nullptr;
}
void CurlHttpRequest::attach_release(const ReleaseCallback& cb)
{
	on_release_callback_ = cb;
}
const void* CurlHttpRequest::content() const
{
	if (!memory_ || content_ == nullptr)
		return nullptr;
	return content_->c_str();
}

size_t CurlHttpRequest::content_length() const
{
	if (!memory_ || content_ == nullptr)
		return 0;
	return content_->length();
}

bool CurlHttpRequest::OnEasyHandleCreated()
{
	if (!CurlHttpRequestBase::OnEasyHandleCreated())
		return false;

	curl_easy_setopt(easy_handle_, CURLOPT_HEADERDATA, this);
	curl_easy_setopt(easy_handle_, CURLOPT_HEADERFUNCTION, WriteHeader);

	if (memory_) {
		curl_easy_setopt(easy_handle_, CURLOPT_WRITEDATA, this);
		curl_easy_setopt(easy_handle_, CURLOPT_WRITEFUNCTION, WriteMemory);
	} else {
		if(range_start_ >= 0) {
			std::string range;
			char range_buf[64];
			snprintf(range_buf, sizeof(range_buf), "%lld-", range_start_);
			range = range_buf;
			curl_easy_setopt(easy_handle(), CURLOPT_RANGE, range.c_str());
			curl_easy_setopt(easy_handle(), CURLOPT_WRITEDATA, this);
			curl_easy_setopt(easy_handle(), CURLOPT_WRITEFUNCTION, WriteOSFileRange);
		}
		else
		{
			curl_easy_setopt(easy_handle(), CURLOPT_WRITEDATA, this);
			curl_easy_setopt(easy_handle(), CURLOPT_WRITEFUNCTION, WriteOSFile);
		}
	}

	if (progress_callback_ || speed_callback_) {
		curl_easy_setopt(easy_handle(), CURLOPT_NOPROGRESS, 0L);
		curl_easy_setopt(easy_handle(), CURLOPT_PROGRESSDATA, this);
		curl_easy_setopt(easy_handle(), CURLOPT_PROGRESSFUNCTION, ProgressCB);
	}

	return true;
}

bool CurlHttpRequest::OpenFileForWrite()
{
	if (file_handle_)
		return true;

	try {
		const auto path = ToFileSystemPath(download_file_path_);
		EnsureParentDirectory(path);
		FILE* file = OpenBinaryFile(path, "wb", L"wb");
		if (file == nullptr) {
			std::cerr << "ERROR: Open local file failed: " << FilePathForLog(path) << "\n";
			return false;
		}
		file_handle_.reset(file);
		return true;
	} catch (...) {
		return false;
	}
}

bool CurlHttpRequest::OpenFileForRangeWrite()
{
	try {
		if (!file_handle_) {
			const auto path =
				ToFileSystemPath(download_file_path_ + L".tmp");
			EnsureParentDirectory(path);

			FILE* file = OpenBinaryFile(path, "r+b", L"r+b");
			if (file == nullptr)
				file = OpenBinaryFile(path, "w+b", L"w+b");
			if (file == nullptr) {
				std::cerr << "ERROR: Open local file failed: "
						  << FilePathForLog(path) << "\n";
				return false;
			}
			file_handle_.reset(file);

			if (range_start_ >= 0) {
#ifdef _WIN32
				const int seek_result =
					_fseeki64(file_handle_.get(), range_start_, SEEK_SET);
#else
				const int seek_result =
					fseeko(file_handle_.get(),
						   static_cast<off_t>(range_start_), SEEK_SET);
#endif
				if (seek_result != 0) {
					std::cerr << "ERROR: Seek local file failed, position: "
							  << range_start_ << "\n";
				}
			}
		}

		if (!cfg_file_handle_) {
			const auto cfg_path =
				ToFileSystemPath(download_file_path_ + L".cfg");
			EnsureParentDirectory(cfg_path);
			FILE* cfg_file = OpenBinaryFile(cfg_path, "w+b", L"w+b");
			if (cfg_file == nullptr) {
				std::cerr << "ERROR: Open cfg file failed: "
						  << FilePathForLog(cfg_path) << "\n";
				return false;
			}
			cfg_file_handle_.reset(cfg_file);
		}
		return true;
	} catch (...) {
		return false;
	}
}

size_t CurlHttpRequest::WriteCfgFile()
{
	if(!cfg_file_handle_) 
		return 0;

	if(fseek(cfg_file_handle_.get(), 0, SEEK_SET) != 0)
	{
		LOG_ERR(L"Seek to cfg file begin error");
		return 0;
	}

	size_t bytes_written = fwrite(&range_start_, 1, sizeof(long long), cfg_file_handle_.get());
	if (bytes_written != sizeof(long long)) {
		LOG_ERR(L"Write cfg file error");
		return 0;
	}

	if(fflush(cfg_file_handle_.get()) != 0)
	{
		LOG_ERR(L"Flush cfg file error");
		return 0; 
	}

	return bytes_written;
}

void CurlHttpRequest::OnTransferDone()
{
	curl_easy_getinfo(easy_handle_,
		CURLINFO_RESPONSE_CODE,
		&response_code_);
	CurlHttpRequestBase::OnTransferDone();

	if (!memory_ && file_handle_) {
		file_handle_.reset(nullptr);
		if(cfg_file_handle_){
			cfg_file_handle_.reset(nullptr);
		}
	}

	curl_easy_getinfo(easy_handle_,
		CURLINFO_SIZE_DOWNLOAD,
		&download_size_);

	curl_easy_getinfo(easy_handle_,
		CURLINFO_SPEED_DOWNLOAD,
		&download_speed_);

	curl_easy_getinfo(easy_handle_,
		CURLINFO_SIZE_UPLOAD,
		&upload_size_);

	curl_easy_getinfo(easy_handle_,
		CURLINFO_SPEED_UPLOAD,
		&upload_speed_);
}

void CurlHttpRequest::OnEasyHandleDestroyed()
{
	CurlHttpRequestBase::OnEasyHandleDestroyed();
	if (file_handle_)
		file_handle_.reset(nullptr);
	if (cfg_file_handle_)
		cfg_file_handle_.reset(nullptr);

	NotifyCompletion();
}

void CurlHttpRequest::OnError()
{
	CurlHttpRequestBase::OnError();

	if (file_handle_) {
		file_handle_.reset(nullptr);
		// break point transfer should not
		// delete temp file while http error occurred.
		if(!cfg_file_handle_){
			// The temporary file is retained after transfer errors so that a
			// later range request can resume the download.
		}
	}
	if(cfg_file_handle_) {
		cfg_file_handle_.reset(nullptr);
	}
}

void CurlHttpRequest::NotifyCompletion()
{
	if (completion_notified_)
		return;
	completion_notified_ = true;

	const bool succeed = download_ok();
	if (!succeed &&
		(response_code_ == 200 || response_code_ == 206 ||
		 response_code_ == 0)) {
		// Preserve the transport error when no valid HTTP status is available.
		response_code_ = static_cast<int>(result_);
	}

	if (transfer_callback_)
	{
		TransferCallback cb = std::move(transfer_callback_);
		transfer_callback_ = nullptr;
		try {
			cb(upload_size_, upload_speed_, download_size_, download_speed_);
		} catch (...) {
		}
	}

	if (memory_) {
		if (content_callback_) {
			ContentCallback cb = std::move(content_callback_);
			content_callback_ = nullptr;
			try {
				cb(content_, succeed, response_code_);
			} catch (...) {
			}
		}
	} else if (file_callback_) {
		CompletionCallback cb = std::move(file_callback_);
		file_callback_ = nullptr;
		try {
			cb(succeed, response_code_);
		} catch (...) {
		}
	}

	progress_callback_ = nullptr;
	speed_callback_ = nullptr;
}

void CurlHttpRequest::NotifyProgress(
	double dltotal, double dlnow, double ultotal, double ulnow)
{
	if (progress_callback_)
	{
		if (callback_message_loop_ != nullptr) {
			// Note: nbase::Bind removed - message loop posting not available
			progress_callback_(ultotal, ulnow, dltotal, dlnow);
		}
		else {
			progress_callback_(ultotal, ulnow, dltotal, dlnow);
		}
	}

	if (speed_callback_)
	{
		auto time_now = std::chrono::steady_clock::now();
		auto time_delta = time_now - time_old_;
		if (std::chrono::duration_cast<std::chrono::microseconds>(time_delta).count() > 500000) {
			double upload_speed = (ulnow - upload_old_) * 1000000.0 / std::chrono::duration_cast<std::chrono::microseconds>(time_delta).count();
			double download_speed = (dlnow - download_old_) * 1000000.0 / std::chrono::duration_cast<std::chrono::microseconds>(time_delta).count();

			upload_old_ = ulnow;
			download_old_ = dlnow;
			time_old_ = time_now;

			if (callback_message_loop_ != nullptr) {
				// Post task to message loop - simplified
				speed_callback_(upload_speed, download_speed);
			}
			else {
				speed_callback_(upload_speed, download_speed);
			}
		}
	}

}


}
