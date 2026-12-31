#include "update_windows.h"

#include "app_name.h"
#include "win.h"

#include <wincrypt.h>
#include <bcrypt.h>
#include <winhttp.h>

#include <algorithm>
#include <cstring>
#include <vector>

namespace vkey {
namespace {

using Internet = std::unique_ptr<void, Closer<WinHttpCloseHandle>>;
using Key = std::unique_ptr<void, Closer<BCryptDestroyKey>>;
using Certificate = std::unique_ptr<const CERT_CONTEXT, Closer<CertFreeCertificateContext>>;

constexpr int kTimeoutMs = 30000;
// For a whole download, which the limit of each read doesn't bound.
constexpr ULONGLONG kLongestDownloadMs = 600000;

// The open request and the connection it needs.
struct Exchange {
  Internet server;
  Internet request;
};

std::string last_error() { return "error " + std::to_string(GetLastError()); }

// HTTPS only, redirects included. No cookies, and a name without a version.
Internet open_session() {
  Internet session(WinHttpOpen(L"PhinKey", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                               WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
  if (session) {
    WinHttpSetTimeouts(session.get(), kTimeoutMs, kTimeoutMs, kTimeoutMs, kTimeoutMs);
  }
  return session;
}

// Sends a GET and takes the answer's headers.
std::optional<Exchange> request(HINTERNET session, const std::string &url, std::string &why) {
  const std::wstring wide = widen(url);
  wchar_t host[256] = {};
  wchar_t path[2048] = {};
  URL_COMPONENTS parts{};
  parts.dwStructSize = sizeof parts;
  parts.lpszHostName = host;
  parts.dwHostNameLength = 256;
  parts.lpszUrlPath = path;
  parts.dwUrlPathLength = 2048;
  if (!WinHttpCrackUrl(wide.c_str(), 0, 0, &parts) || parts.nScheme != INTERNET_SCHEME_HTTPS) {
    why = "not https";
    return {};
  }
  Exchange exchange;
  exchange.server.reset(WinHttpConnect(session, host, parts.nPort, 0));
  if (exchange.server) {
    exchange.request.reset(WinHttpOpenRequest(exchange.server.get(), L"GET", path, nullptr,
                                              WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                              WINHTTP_FLAG_SECURE));
  }
  const HINTERNET sent = exchange.request.get();
  DWORD off = WINHTTP_DISABLE_COOKIES;
  DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
  if (!sent || !WinHttpSetOption(sent, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off) ||
      !WinHttpSetOption(sent, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof redirects) ||
      !WinHttpSendRequest(sent, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0,
                          0) ||
      !WinHttpReceiveResponse(sent, nullptr)) {
    why = last_error();
    return {};
  }
  return exchange;
}

std::optional<std::string> read_body(HINTERNET answer, uint64_t limit, std::string &why) {
  const ULONGLONG begun = GetTickCount64();
  DWORD status = 0;
  DWORD size = sizeof status;
  if (!WinHttpQueryHeaders(answer, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                           WINHTTP_HEADER_NAME_BY_INDEX, &status, &size,
                           WINHTTP_NO_HEADER_INDEX) ||
      status != HTTP_STATUS_OK) {
    why = "status " + std::to_string(status);
    return {};
  }
  std::string body;
  std::vector<char> chunk(64 << 10);
  for (;;) {
    DWORD waiting = 0;
    if (GetTickCount64() - begun > kLongestDownloadMs) {
      why = "took too long";
      return {};
    }
    if (!WinHttpQueryDataAvailable(answer, &waiting)) {
      why = last_error();
      return {};
    }
    // Only what has arrived, so that a trickle can't keep a read going past the deadline.
    const DWORD wanted = std::min(waiting, static_cast<DWORD>(chunk.size()));
    DWORD read = 0;
    if (wanted > 0 && !WinHttpReadData(answer, chunk.data(), wanted, &read)) {
      why = last_error();
      return {};
    }
    if (read == 0) return body;
    if (body.size() + read > limit) {
      why = "too large";
      return {};
    }
    body.append(chunk.data(), read);
  }
}

// One session for all of them, so the connection is used again.
std::optional<std::vector<std::string>> get(const std::vector<std::string> &urls, uint64_t limit,
                                            std::string &why) {
  const Internet session = open_session();
  if (!session) {
    why = last_error();
    return {};
  }
  std::vector<std::string> files;
  for (const std::string &url : urls) {
    std::optional<std::string> body;
    if (const auto exchange = request(session.get(), url, why)) {
      body = read_body(exchange->request.get(), limit, why);
    }
    if (!body) {
      why = url.substr(url.rfind('/') + 1) + ": " + why;
      return {};
    }
    files.push_back(std::move(*body));
  }
  return files;
}

std::string digest(const std::string &bytes) {
  unsigned char hash[32] = {};
  if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0,
                 reinterpret_cast<PUCHAR>(const_cast<char *>(bytes.data())),
                 static_cast<ULONG>(bytes.size()), hash, sizeof hash) != 0) {
    return {};
  }
  return std::string(reinterpret_cast<const char *>(hash), sizeof hash);
}

std::string sha256(const std::string &bytes) {
  static constexpr char kDigits[] = "0123456789abcdef";
  std::string out;
  for (const unsigned char byte : digest(bytes)) {
    out += kDigits[byte >> 4];
    out += kDigits[byte & 15];
  }
  return out;
}

Key public_key() {
  std::vector<BYTE> der(std::strlen(UPDATE_CERTIFICATE));
  DWORD size = static_cast<DWORD>(der.size());
  if (!CryptStringToBinaryA(UPDATE_CERTIFICATE, 0, CRYPT_STRING_BASE64, der.data(), &size, nullptr,
                            nullptr)) {
    return {};
  }
  const Certificate certificate(CertCreateCertificateContext(X509_ASN_ENCODING, der.data(), size));
  if (!certificate) return {};
  BCRYPT_KEY_HANDLE key = nullptr;
  if (!CryptImportPublicKeyInfoEx2(X509_ASN_ENCODING,
                                   &certificate->pCertInfo->SubjectPublicKeyInfo, 0, nullptr,
                                   &key)) {
    return {};
  }
  return Key(key);
}

bool is_signed(const std::string &list, const std::string &signature) {
  const Key key = public_key();
  std::string hash = digest(list);
  if (!key || hash.empty()) return false;
  BCRYPT_PKCS1_PADDING_INFO padding{BCRYPT_SHA256_ALGORITHM};
  return BCryptVerifySignature(key.get(), &padding, reinterpret_cast<PUCHAR>(hash.data()),
                               static_cast<ULONG>(hash.size()),
                               reinterpret_cast<PUCHAR>(const_cast<char *>(signature.data())),
                               static_cast<ULONG>(signature.size()), BCRYPT_PAD_PKCS1) == 0;
}

bool save_file(const std::filesystem::path &path, const std::string &bytes) {
  const HANDLE opened = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
  if (opened == INVALID_HANDLE_VALUE) return false;
  const Handle file(opened);
  DWORD written = 0;
  return WriteFile(file.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
         written == bytes.size() && FlushFileBuffers(file.get());
}

bool move_file(const std::filesystem::path &from, const std::filesystem::path &to) {
  return MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

void pause() { Sleep(100); }

}  // namespace

bool can_update() { return UPDATE_CERTIFICATE[0] != '\0'; }

UpdatePorts windows_update_ports() { return {get, is_signed, sha256, save_file, move_file, pause}; }

}  // namespace vkey
