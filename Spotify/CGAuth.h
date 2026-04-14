#ifndef CGAUTH_H
#define CGAUTH_H

#include <string>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <algorithm>
#include <windows.h>
#include <Wbemidl.h>
#include <comdef.h>
#include <openssl/evp.h>
#include <openssl/aes.h>
#include <openssl/sha.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <openssl/bio.h>
#include <curl/curl.h>
#include "json.hpp"   

 // Link required libraries
#pragma comment(lib, "wbemuuid.lib")  // WMI library
#pragma comment(lib, "libcurl.lib")   // cURL library
#pragma comment(lib, "libssl.lib")    // OpenSSL SSL library
#pragma comment(lib, "libcrypto.lib") // OpenSSL Crypto library

using json = nlohmann::json;

class CGAuth {
private:
    static const std::string API_URL;
    static const std::string YOUR_APP_NAME;
    static std::string API_KEY;
    static std::string API_SECRET;
    static const std::string SSL_KEY;

    static std::string ToHex(const unsigned char* data, size_t len);
    static std::string ToUpper(std::string str);
    static std::string GetWMIProperty(const std::string& wmiClass, const std::string& property);
    static size_t WriteCallback(void* contents, size_t size, size_t nmemb, void* userp);
    static std::string Base64Encode(const std::string& input);
    static std::string Base64Decode(const std::string& input);

public:
    static std::string GenerateRequestId();
    static std::string GetHWID();
    static std::string EncryptPayload(const json& params);
    static std::string DecryptPayload(const std::string& encrypted);
    static bool VerifyHMAC(const std::string& data, const std::string& hmac, const std::string& requestId);
    static json AuthLicense(const std::string& licenseKey, const std::string& hwid);
    static json AuthUser(const std::string& username, const std::string& password, const std::string& hwid);
};

#endif  // CGAUTH_H
