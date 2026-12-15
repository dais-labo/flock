#pragma once

#include <cstdlib>
#include <curl/curl.h>
#include <string>

namespace flock {

// The curl shipped inside the extension binaries is built on images whose CA bundle path
// is baked into the library (/etc/pki/tls/certs/ca-bundle.crt on RHEL images). On hosts
// where that path does not exist, every HTTPS request fails with CURLE_SSL_CACERT before
// a single byte is exchanged, which surfaces as an empty body and HTTP code 0. FLOCK_CA_BUNDLE
// points curl at a bundle that does exist, so users do not have to patch the host.
// CURL_CA_BUNDLE is accepted too because that is the name people reach for first.
inline void ApplyCaBundleOverride(CURL* curl) {
    const char* ca_bundle = std::getenv("FLOCK_CA_BUNDLE");
    if (ca_bundle == nullptr || *ca_bundle == '\0') {
        ca_bundle = std::getenv("CURL_CA_BUNDLE");
    }
    if (ca_bundle != nullptr && *ca_bundle != '\0') {
        curl_easy_setopt(curl, CURLOPT_CAINFO, ca_bundle);
    }
}

// Certificate verification is on by default. FLOCK_INSECURE=1 turns it off for proxies
// and self-signed test servers, which is the only case it is good for.
inline bool TlsVerificationDisabled() {
    const char* insecure = std::getenv("FLOCK_INSECURE");
    return insecure != nullptr && std::string(insecure) == "1";
}

inline void ApplyTlsOptions(CURL* curl) {
    ApplyCaBundleOverride(curl);
    if (TlsVerificationDisabled()) {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    }
}

// "Empty response from provider (HTTP 0)" reads like the provider is down when the request
// never left the machine. The transport answer (curl's code, its message, and the verbose
// buffer) belongs in the error the user sees. Returns "" when the transfer itself succeeded.
inline std::string DescribeCurlError(CURLcode result, const char* error_buffer) {
    if (result == CURLE_OK) {
        return "";
    }

    const std::string description = curl_easy_strerror(result);
    std::string message = " (curl " + std::to_string(static_cast<int>(result)) + "): " + description;

    if (error_buffer != nullptr && *error_buffer != '\0') {
        std::string detail(error_buffer);
        while (!detail.empty() && (detail.back() == '\n' || detail.back() == '\r' || detail.back() == ' ')) {
            detail.pop_back();
        }
        if (!detail.empty() && description.find(detail) == std::string::npos) {
            message += ": " + detail;
        }
    }

    switch (result) {
        // CURLE_SSL_CACERT is curl's alias of CURLE_PEER_FAILED_VERIFICATION (both 60)
        case CURLE_SSL_CACERT:
        // The CA path compiled into the build is missing or unreadable: this is what a
        // CA bundle baked for another distribution looks like.
        case CURLE_SSL_CACERT_BADFILE:
        case CURLE_SSL_CONNECT_ERROR:
            message += " - no usable CA bundle in this build; set FLOCK_CA_BUNDLE to a CA file "
                       "such as /etc/ssl/certs/ca-certificates.crt";
            break;
        case CURLE_COULDNT_RESOLVE_HOST:
        case CURLE_COULDNT_RESOLVE_PROXY:
        case CURLE_COULDNT_CONNECT:
            message += " - the provider URL is not reachable from here, check BASE_URL, the network and any proxy";
            break;
        case CURLE_OPERATION_TIMEDOUT:
            message += " - the provider did not answer before the timeout";
            break;
        default:
            break;
    }
    return message;
}

}// namespace flock
