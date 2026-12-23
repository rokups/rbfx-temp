// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Core/Profiler.h"
#include "Urho3D/Core/Timer.h"
#include "Urho3D/IO/Log.h"
#include "Urho3D/Network/HttpRequest.h"

#ifdef URHO3D_PLATFORM_WEB
#include <emscripten/fetch.h>
#else
#include <Civetweb/civetweb.h>
#ifndef _WIN32
#include <pthread.h>
#include <signal.h>
#endif
#endif

#include "Urho3D/DebugNew.h"

namespace Urho3D
{

static const unsigned ERROR_BUFFER_SIZE = 256;
static const unsigned READ_BUFFER_SIZE = 1024;

#ifndef URHO3D_PLATFORM_WEB
/// Return the file with the trusted certificates. An empty string still enables the check of the certificate.
static const char* GetCertificateList()
{
    if (const char* fileName = getenv("SSL_CERT_FILE"))
        return fileName;

    for (const char* fileName :
        {"/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt", "/etc/ssl/cert.pem"})
    {
        if (FILE* file = fopen(fileName, "rb"))
        {
            fclose(file);
            return fileName;
        }
    }
    return "";
}
#endif

#if defined(URHO3D_PLATFORM_WEB)
void LogFetch(const ea::string& ctx, emscripten_fetch_t* fetch)
{
    URHO3D_LOGDEBUG(
        "{} "
        "readyState={} "
        "status={} "
        "statusText={} "
        "totalBytes={} "
        "dataOffset={} "
        "numBytes={} "
        "data={} "
        "url={} "
        "userData={} "
        "id={}",
        ctx,
        fetch->readyState,
        fetch->status,
        &fetch->statusText[0],
        fetch->totalBytes,
        fetch->dataOffset,
        fetch->numBytes,
        fetch->data ? "true" : "false",
        fetch->url ? fetch->url : "",
        fetch->userData ? "true" : "false",
        fetch->id);
}
#endif

HttpRequest::HttpRequest(
    const ea::string& url, const ea::string& verb, const ea::vector<ea::string>& headers, const ea::string& postData)
    : url_(url.trimmed())
    , verb_(!verb.empty() ? verb : "GET")
    , headers_(headers)
    , postData_(postData)
{
    URHO3D_PROFILE("HttpRequest");

    // Size of response is unknown, so just set maximum value. The position will also be changed
    // to maximum value once the request is done, signaling end for Deserializer::IsEof().
    size_ = M_MAX_UNSIGNED;
    URHO3D_LOGDEBUG("HTTP {} request to URL {} {} {}", verb_, url_.ToString(), ea::string::joined(headers, ","), postData);
#if defined(URHO3D_PLATFORM_WEB)
    emscripten_fetch_attr_t attr;
    emscripten_fetch_attr_init(&attr);
    strcpy(attr.requestMethod, verb_.c_str());
    attr.requestData = postData_.c_str();
    attr.requestDataSize = postData_.size();
    attr.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY;
    attr.userData = this;

    attr.onsuccess = [](emscripten_fetch_t * fetch)
    {
        LogFetch("HTTP OnFetchSucceeded", fetch);

        HttpRequest* request = static_cast<HttpRequest*>(fetch->userData);
        MutexLock lock(request->mutex_);
        request->state_ = HTTP_CLOSED;
        if (fetch->numBytes > 0)
        {
            request->readBuffer_.Resize(fetch->numBytes);
            request->readBuffer_.SetData(fetch->data, fetch->numBytes);
        }
        request->requestHandle_ = nullptr;
        request->statusCode_ = fetch->status;

        emscripten_fetch_close(fetch);
    };

    attr.onerror = [](emscripten_fetch_t* fetch)
    {
        LogFetch("HTTP OnFetchError", fetch);

        HttpRequest* request = static_cast<HttpRequest*>(fetch->userData);
        // The destructor closes the fetch, and emscripten_fetch_close can call this function.
        if (!request)
            return;
        MutexLock lock(request->mutex_);
        const bool error = fetch->status == 0;
        request->state_ = error ? HTTP_ERROR : HTTP_CLOSED;
        if (error)
        {
            request->error_ = fetch->statusText;
        }
        request->requestHandle_ = nullptr;
        request->statusCode_ = fetch->status;

        emscripten_fetch_close(fetch);
    };

    attr.onprogress = [](emscripten_fetch_t * fetch)
    {
        LogFetch("HTTP OnFetchProgress", fetch);
    };

    attr.onreadystatechange = [](emscripten_fetch_t * fetch)
    {
        LogFetch("HTTP OnFetchReadyStateChange", fetch);
    };

    if (!headers_.empty())
    {
        for (const auto& header : headers_)
        {
            const auto pair = header.trimmed().split(':');

            const auto expectedSize = 2;
            if (pair.size() != expectedSize)
            {
                URHO3D_LOGWARNING("HTTP ignoring header '{}' with unexpected format, expected format 'key: value'", header);
                continue;
            }

            const auto keyIndex = 0;
            const auto& key = pair[keyIndex].trimmed();
            if (key.empty())
            {
                URHO3D_LOGWARNING("HTTP ignoring header '{}' with empty key", header);
                continue;
            }

            const auto valueIndex = 1;
            const auto& value = pair[valueIndex].trimmed();
            if (value.empty())
            {
                URHO3D_LOGWARNING("HTTP ignoring header '{}' with empty value", header);
                continue;
            }

            requestHeadersStr_.push_back(key);
            requestHeadersStr_.push_back(value);
        }

        if (!requestHeadersStr_.empty())
        {
            for (const auto& rh : requestHeadersStr_)
            {
                requestHeaders_.push_back(rh.c_str());
            }
            requestHeaders_.push_back(nullptr);
            attr.requestHeaders = requestHeaders_.data();
        }
    }

    requestHandle_ = emscripten_fetch(&attr, url.c_str());

    if (requestHandle_)
        state_ = HTTP_OPEN;
#elif defined(URHO3D_THREADING)
    static bool sslInitialized = false;
    if (!sslInitialized)
    {
        mg_init_library(MG_FEATURES_TLS);
        sslInitialized = true;
    }
    // Start the worker thread to actually create the connection and read the response data.
    Run();
#else
    URHO3D_LOGERROR("HTTP request will not execute as threading is disabled");
#endif  // URHO3D_PLATFORM_WEB
}

HttpRequest::~HttpRequest()
{
#ifdef URHO3D_PLATFORM_WEB
    if (requestHandle_)
    {
        auto* fetch = static_cast<emscripten_fetch_t*>(requestHandle_);
        fetch->userData = nullptr;
        emscripten_fetch_close(fetch);
        requestHandle_ = nullptr;
    }
#else
    {
        // The worker thread can wait for the server without a timeout.
        MutexLock lock(mutex_);
        isAborted_ = true;
        if (connection_)
            mg_abort_connection(connection_);
    }
#endif
    Stop();
}

void HttpRequest::ThreadFunction()
{
#ifndef URHO3D_PLATFORM_WEB
    URHO3D_PROFILE_THREAD("HttpRequest Thread");

#ifndef _WIN32
    // The destructor shuts down the socket. A write to it, for example "close_notify" of TLS, must not kill the process.
    sigset_t blockedSignals;
    sigemptyset(&blockedSignals);
    sigaddset(&blockedSignals, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &blockedSignals, nullptr);
#endif

    char errorBuffer[ERROR_BUFFER_SIZE];
    char readBuffer[READ_BUFFER_SIZE];
    memset(errorBuffer, 0, sizeof(errorBuffer));

    ea::string headersStr;
    for (unsigned i = 0; i < headers_.size(); ++i)
    {
        // Trim and only add non-empty header strings
        ea::string header = headers_[i].trimmed();
        if (header.length())
            headersStr += header + "\r\n";
    }

    ea::string target = url_.path_.empty() ? "/" : url_.path_;
    if (!url_.query_.empty())
        target += "?" + url_.query_;

    // Initiate the connection. This may block due to DNS query
    mg_connection* connection = nullptr;
    if (url_.scheme_.comparei("https") >= 0)
    {
        const mg_client_options options{url_.host_.c_str(), url_.port_, nullptr, GetCertificateList()};
        connection = mg_connect_client_secure(&options, errorBuffer, sizeof(errorBuffer));
    }
    else
        connection = mg_connect_client(url_.host_.c_str(), url_.port_, 0, errorBuffer, sizeof(errorBuffer));

    if (connection)
    {
        {
            MutexLock lock(mutex_);
            if (isAborted_)
            {
                mg_close_connection(connection);
                return;
            }
            connection_ = connection;
        }

        if (!postData_.empty())
            headersStr += Format("Content-Length: {}\r\n", postData_.length());

        mg_printf(connection,
            "%s %s HTTP/1.0\r\n"
            "Host: %s\r\n"
            "%s"
            "\r\n"
            "%s", verb_.c_str(), target.c_str(), url_.host_.c_str(), headersStr.c_str(), postData_.c_str());

        if (mg_get_response(connection, errorBuffer, sizeof(errorBuffer), -1) < 0)
        {
            CloseConnection(connection);
            connection = nullptr;
        }
    }

    {
        MutexLock lock(mutex_);
        state_ = connection ? HTTP_OPEN : HTTP_ERROR;

        // If no connection could be made, store the error and exit
        if (state_ == HTTP_ERROR)
        {
            error_ = ea::string(&errorBuffer[0]);
            return;
        }
    }

    // Loop while should run, read data from the connection, copy to the main thread buffer if there is space
    while (shouldRun_)
    {
        // Read less than full buffer to be able to distinguish between full and empty ring buffer. Reading may block
        int bytesRead = mg_read(connection, readBuffer, sizeof(readBuffer));
        if (bytesRead <= 0)
            break;

        MutexLock lock(mutex_);
        unsigned writePos = readBuffer_.GetSize();
        readBuffer_.Resize(writePos + bytesRead);
        memcpy(readBuffer_.GetModifiableData() + writePos, readBuffer, bytesRead);
    }

    if (const mg_response_info* response = mg_get_response_info(connection))
    {
        statusCode_ = response->status_code;
    }
    // Close the connection
    CloseConnection(connection);
    {
        MutexLock lock(mutex_);
        state_ = HTTP_CLOSED;
    }
#endif  // URHO3D_PLATFORM_WEB
}

#ifndef URHO3D_PLATFORM_WEB
void HttpRequest::CloseConnection(mg_connection* connection)
{
    {
        MutexLock lock(mutex_);
        connection_ = nullptr;
    }
    mg_close_connection(connection);
}
#endif

unsigned HttpRequest::Read(void* dest, unsigned size)
{
    MutexLock lock(mutex_);
    const unsigned readSize = ea::min(readBuffer_.GetSize() - readPosition_, size);
    memcpy(dest, readBuffer_.GetData() + readPosition_, readSize);
    readPosition_ += readSize;
    return readSize;
}

unsigned HttpRequest::Seek(unsigned position)
{
    return 0;
}

bool HttpRequest::IsEof() const
{
    MutexLock lock(mutex_);
    return GetAvailableSize() == 0;
}

ea::string HttpRequest::GetError() const
{
    MutexLock lock(mutex_);
    return error_;
}

HttpRequestState HttpRequest::GetState() const
{
    MutexLock lock(mutex_);
    return state_;
}

unsigned HttpRequest::GetAvailableSize() const
{
    MutexLock lock(mutex_);
    return readBuffer_.GetSize() - readPosition_;
}

int HttpRequest::GetStatusCode() const
{
    return statusCode_;
}

}
