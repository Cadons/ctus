/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */

#ifndef INCLUDE_TUSCLIENT_H_
#define INCLUDE_TUSCLIENT_H_

#include <atomic>
#include <boost/uuid/uuid.hpp>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>

#include "TusStatus.h"
#include "ctus.h"
#include "logging/ILogger.h"

using std::string;
using std::unique_ptr;
using std::filesystem::path;

/**
 * @brief The TusClient class represents a client for uploading files using the
 * TUS protocol.
 *
 * This class provides methods for uploading, canceling, resuming, stopping, and
 * retrying file uploads. It also provides methods for retrieving the upload
 * progress and status.
 */
namespace TUS {
    namespace Repository {
        template<typename T>
        class IRepository;
    } // namespace Repository
    namespace Cache {
        class TUSFile;
    } // namespace Cache

    namespace Chunk {
        template<typename T>
        class IFileChunker;
        class TUSChunk;
    } // namespace Chunk

    namespace Http {
        class IHttpClient;
    } // namespace Http

    /**
     * @brief Connection options for TusClient.
     */
    struct EXPORT_CTUS TusClientOptions {
        /**
         * @brief If true, the server TLS certificate and host name are NOT verified.
         * Default false (certificates are verified). Set it to true only for local
         * testing (for example a self-signed certificate): the upload and the bearer
         * token are then exposed to man-in-the-middle attacks.
         */
        bool skipTlsVerification = false;

        /**
         * @brief Optional CA bundle (PEM file) used to verify the server certificate,
         * for example for a server with a private CA. Empty: system CA store.
         */
        std::string caBundlePath;

        /**
         * @brief Log level of the client.
         */
        Logging::LogLevel logLevel = Logging::LogLevel::_NONE_;
    };

    /*
     * @brief The ITusClient class represents an interface for a client for
     * uploading files using the TUS protocol.
     */
    class EXPORT_CTUS ITusClient {
    public:
        virtual ~ITusClient() = default;

        virtual bool upload() = 0;

        virtual void cancel() = 0;

        virtual bool resume() = 0;

        virtual void stop() = 0;

        virtual void pause() = 0;

        [[nodiscard]] virtual float progress() const = 0;

        virtual TusStatus status() = 0;

        virtual bool retry() = 0;

        /**
         * @brief set the time that TUS library have to wait between 2 chunk upload
         * @param ms
         */
        virtual void setRequestTimeout(std::chrono::milliseconds ms) = 0;

        // Getters
        [[nodiscard]] virtual path getFilePath() const = 0;

        [[nodiscard]] virtual string getUrl() const = 0;

        /**
         * @brief get the time that TUS library have to wait between 2 chunk upload
         * @return The time in ms
         */
        [[nodiscard]] virtual std::chrono::milliseconds getRequestTimeout() const = 0;
    };

    /**
     * @brief The TusClient class represents a client for uploading files using the
     * TUS protocol.
     */
    class EXPORT_CTUS TusClient : public ITusClient {
    private:
        using OnSuccessCallback = std::function<void(std::string, std::string)>;
        using OnErrorCallback = std::function<void(std::string, std::string)>;
        string m_url;
        path m_filePath;
        std::atomic<TusStatus> m_status;

        int m_chunkNumber = 0;
        int m_uploadedChunks = 0;
        string m_tusLocation;
        int m_uploadOffset = 0;
        size_t m_uploadLength = 0;
        std::chrono::milliseconds m_requestTimeout = std::chrono::milliseconds(
            0); /*This timeout is the time waited between one requests, it is in ms,
                   and it can be changed by the user*/

        std::atomic<float> m_progress{0};
        std::unique_ptr<Http::IHttpClient> m_httpClient;
        std::shared_ptr<Cache::TUSFile> m_tusFile;
        std::unique_ptr<Repository::IRepository<Cache::TUSFile> > m_cacheManager;
        std::unique_ptr<Chunk::IFileChunker<Chunk::TUSChunk> > m_fileChunker;
        std::unique_ptr<Logging::ILogger> m_logger;
        int m_retry; // Number of retries for the upload

        std::string m_appName;

        void getUploadInfo();

        void createTusFile();

        boost::uuids::uuid m_uuid;

        string getUUIDString() const;

        bool uploadChunks();

        void uploadChunk(int chunkNumber);

        void initialize(int chunkSize);

        /**
         * @brief Sanitize the url string
         * @return
         */
        void sanitizeUrl();

    public:
        TusClient(string appName, string url, path filePath, int chunkSize,
                  Logging::LogLevel logLevel = Logging::LogLevel::_NONE_);

        TusClient(string appName, string url, path filePath, Logging::LogLevel logLevel = Logging::LogLevel::_NONE_);

        /**
         * @brief Creates a client with explicit connection options
         * (for example TusClientOptions::skipTlsVerification).
         */
        TusClient(string appName, string url, path filePath, const TusClientOptions &options);

        ~TusClient() override;

        /**
         * @brief Uploads the file to the server using the TUS protocol.
         */
        bool upload() override;

        /**
         * @brief Cancels the upload.
         */
        void cancel() override;

        /**
         * @brief Resumes the upload.
         */
        bool resume() override;

        /**
         * @brief Stops the upload.
         */
        void stop() override;

        /**
         * @brief Returns the progress of the upload.
         *
         * @return The progress of the upload as a percentage.
         */
        float progress() const override;

        /**
         * @brief Returns the status of the upload.
         *
         * @return The status of the upload.
         */
        TusStatus status() override;

        /**
         * @brief Retries the upload.
         */
        bool retry() override;

        /**
         * @brief Pauses the upload.
         */
        void pause() override;

        /**
         * @brief Returns the server information for the TUS server.
         * this function can be used to understand which extensions are supported by
         * the server.
         * @return The server information.
         */

        std::map<std::string, std::string, std::less<> > getTusServerInformation() const;

        path getFilePath() const override;

        string getUrl() const override;

        void setRequestTimeout(std::chrono::milliseconds ms) override;

        std::chrono::milliseconds getRequestTimeout() const override;

        /**
         * @brief set the authorization token, verify that token is valid,
         * if not update the token and pass the updated once
         */
        void setBearerToken(const std::string &token) const;

        /**
         * @brief This function return if token is set,
         * if token is set
         */
        bool isTokenSet() const;

        /**
         * @brief Enable or disable TLS certificate and host name verification
         * (enabled by default). Disabling it exposes the upload and the bearer
         * token to man-in-the-middle attacks: use it only for local testing.
         */
        void setTlsVerification(bool verify) const;

        /**
         * @brief Returns true if TLS certificates are verified (the default).
         */
        [[nodiscard]] bool isTlsVerificationEnabled() const;

        /**
         * @brief Use a custom CA bundle (PEM file) to verify the server
         * certificate, for example for a server with a private CA.
         */
        void setCaBundle(const std::string &caBundlePath) const;

        /**
         * @brief Handles the process that occurs after a successful file upload.
         * This function may include actions such as cleanup, reporting progress, or triggering post-upload workflows.
         * @ param header Details regarding the successful upload, such as the response header.
         */
    private:
        void handleSuccessfulUpload(const string &header);

        /**
         * @brief Handles conflicts that occur during an upload process in the TUS library.
         * @param header Details regarding the conflict to be resolved.
         */
        void handleUploadConflict(const string &header);

        /**
         * @brief Handle errors encountered during the upload process.
         * @param header An integer representing the specific error encountered.
         */
       [[noreturn]] void handleUploadError(const string &header);
    };
} // namespace TUS
#endif // INCLUDE_TUSCLIENT_H_
