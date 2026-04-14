#include "CGAuth.h"
#pragma warning(disable: 4996)

// ============================================================================
// STATIC MEMBER INITIALIZATION
// ============================================================================

const std::string CGAuth::API_URL = "https://cgauth.com/api/v1/";
const std::string CGAuth::YOUR_APP_NAME = "Spotify";
std::string CGAuth::API_KEY = "8d6630985d6813d5796e35d0eef8a8d9400d01bf48271d4d2373b9c0a259a955";
std::string CGAuth::API_SECRET = "6a5f100cba673de1eedce0f25e611f7871277ce8a9781d2f38e369968f3bb444";
const std::string CGAuth::SSL_KEY = "c43c660c3fc787c858e5df98743f607b88471689bf215fe197c5e7a40fea58ca";

// ============================================================================
// BASE64 HELPER FUNCTIONS
// ============================================================================

std::string CGAuth::Base64Encode(const std::string& input) {
    BIO* bio = BIO_new(BIO_s_mem());
    BIO* b64 = BIO_new(BIO_f_base64());
    BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL);
    bio = BIO_push(b64, bio);

    BIO_write(bio, input.c_str(), (int)input.size());
    BIO_flush(bio);

    char* encoded_data = nullptr;
    long encoded_len = BIO_get_mem_data(bio, &encoded_data);

    std::string result(encoded_data, encoded_len);
    BIO_free_all(bio);

    return result;
}

std::string CGAuth::Base64Decode(const std::string& input) {
    BIO* bio = BIO_new_mem_buf(input.c_str(), (int)input.size());
    BIO* b64 = BIO_new(BIO_f_base64());
    BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL);
    bio = BIO_push(b64, bio);

    char decoded[4096];
    int decoded_len = BIO_read(bio, decoded, 4096);
    BIO_free_all(bio);

    return std::string(decoded, decoded_len);
}

// ============================================================================
// HELPER FUNCTIONS
// ============================================================================

std::string CGAuth::ToHex(const unsigned char* data, size_t len) {
    std::stringstream ss;
    ss << std::hex << std::setfill('0');
    for (size_t i = 0; i < len; i++) {
        ss << std::setw(2) << (int)data[i];
    }
    return ss.str();
}

std::string CGAuth::ToUpper(std::string str) {
    for (auto& c : str) c = (char)toupper(c);
    return str;
}

std::string CGAuth::GetWMIProperty(const std::string& wmiClass, const std::string& property) {
    HRESULT hres;
    std::string result = "";

    hres = CoInitializeEx(0, COINIT_MULTITHREADED);
    if (FAILED(hres)) return "";

    hres = CoInitializeSecurity(NULL, -1, NULL, NULL, RPC_C_AUTHN_LEVEL_DEFAULT,
        RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE, NULL);

    IWbemLocator* pLoc = NULL;
    hres = CoCreateInstance(CLSID_WbemLocator, 0, CLSCTX_INPROC_SERVER,
        IID_IWbemLocator, (LPVOID*)&pLoc);

    if (FAILED(hres)) {
        CoUninitialize();
        return "";
    }

    IWbemServices* pSvc = NULL;
    hres = pLoc->ConnectServer(_bstr_t(L"ROOT\\CIMV2"), NULL, NULL, 0, NULL, 0, 0, &pSvc);

    if (FAILED(hres)) {
        pLoc->Release();
        CoUninitialize();
        return "";
    }

    hres = CoSetProxyBlanket(pSvc, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, NULL,
        RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE);

    std::wstring query = L"SELECT " + std::wstring(property.begin(), property.end()) +
        L" FROM " + std::wstring(wmiClass.begin(), wmiClass.end());

    IEnumWbemClassObject* pEnumerator = NULL;
    hres = pSvc->ExecQuery(bstr_t("WQL"), bstr_t(query.c_str()),
        WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, NULL, &pEnumerator);

    if (SUCCEEDED(hres)) {
        IWbemClassObject* pclsObj = NULL;
        ULONG uReturn = 0;

        while (pEnumerator) {
            HRESULT hr = pEnumerator->Next(WBEM_INFINITE, 1, &pclsObj, &uReturn);
            if (0 == uReturn) break;

            VARIANT vtProp;
            std::wstring wProp(property.begin(), property.end());
            hr = pclsObj->Get(wProp.c_str(), 0, &vtProp, 0, 0);

            if (SUCCEEDED(hr) && vtProp.vt == VT_BSTR) {
                _bstr_t bstrVal(vtProp.bstrVal);
                result = (char*)bstrVal;
            }

            VariantClear(&vtProp);
            pclsObj->Release();
            break;
        }
        if (pEnumerator) pEnumerator->Release();
    }

    pSvc->Release();
    pLoc->Release();
    CoUninitialize();

    return result;
}

size_t CGAuth::WriteCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    ((std::string*)userp)->append((char*)contents, size * nmemb);
    return size * nmemb;
}

// ============================================================================
// REQUEST ID GENERATION
// ============================================================================

std::string CGAuth::GenerateRequestId() {
    auto now = std::chrono::system_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    std::string timestamp = std::to_string(ms);
    
    unsigned char randomBytes[16];
    RAND_bytes(randomBytes, 16);
    std::string randomHex = ToHex(randomBytes, 16);
    
    std::string combined = timestamp + randomHex;
    
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256((unsigned char*)combined.c_str(), combined.size(), hash);
    
    std::string result = ToHex(hash, SHA256_DIGEST_LENGTH);
    std::transform(result.begin(), result.end(), result.begin(), ::tolower);
    return result;
}

// ============================================================================
// HWID GENERATION
// ============================================================================

std::string CGAuth::GetHWID() {
    try {
        DWORD volumeSerialNumber = 0;
        if (GetVolumeInformationA("C:\\", NULL, 0, &volumeSerialNumber, NULL, NULL, NULL, 0)) {
            char buffer[32];
            sprintf_s(buffer, sizeof(buffer), "%08X", volumeSerialNumber);
            return std::string(buffer);
        } else {
            // Unlikely fallback
            return "VOLID_ERROR_FALLBACK"; 
        }
    } catch (...) {
        return "UNKNOWN_HWID_ERROR";
    }
}

// ============================================================================
// ENCRYPTION/DECRYPTION
// ============================================================================

std::string CGAuth::EncryptPayload(const json& params) {
    std::string jsonStr = params.dump();
    unsigned char key[SHA256_DIGEST_LENGTH];
    SHA256((unsigned char*)API_SECRET.c_str(), API_SECRET.size(), key);

    unsigned char iv[AES_BLOCK_SIZE];
    RAND_bytes(iv, AES_BLOCK_SIZE);

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    EVP_EncryptInit_ex(ctx, EVP_aes_256_cbc(), NULL, key, iv);

    int len;
    int ciphertext_len;
    unsigned char ciphertext[4096];

    EVP_EncryptUpdate(ctx, ciphertext, &len, (unsigned char*)jsonStr.c_str(), (int)jsonStr.size());
    ciphertext_len = len;

    EVP_EncryptFinal_ex(ctx, ciphertext + len, &len);
    ciphertext_len += len;

    EVP_CIPHER_CTX_free(ctx);

    std::string combined;
    combined.append((char*)iv, AES_BLOCK_SIZE);
    combined.append((char*)ciphertext, ciphertext_len);

    return Base64Encode(combined);
}

std::string CGAuth::DecryptPayload(const std::string& encrypted) {
    std::string decoded = Base64Decode(encrypted);
    unsigned char iv[AES_BLOCK_SIZE];
    memcpy(iv, decoded.c_str(), AES_BLOCK_SIZE);

    unsigned char* ciphertext = (unsigned char*)(decoded.c_str() + AES_BLOCK_SIZE);
    int ciphertext_len = (int)decoded.size() - AES_BLOCK_SIZE;

    unsigned char key[SHA256_DIGEST_LENGTH];
    SHA256((unsigned char*)API_SECRET.c_str(), API_SECRET.size(), key);

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    EVP_DecryptInit_ex(ctx, EVP_aes_256_cbc(), NULL, key, iv);

    unsigned char plaintext[4096];
    int len;
    int plaintext_len;

    EVP_DecryptUpdate(ctx, plaintext, &len, ciphertext, ciphertext_len);
    plaintext_len = len;

    EVP_DecryptFinal_ex(ctx, plaintext + len, &len);
    plaintext_len += len;

    EVP_CIPHER_CTX_free(ctx);

    return std::string((char*)plaintext, plaintext_len);
}

// ============================================================================
// HMAC VERIFICATION
// ============================================================================

bool CGAuth::VerifyHMAC(const std::string& data, const std::string& hmac, const std::string& requestId) {
    std::string combined = data + requestId;
    unsigned char hash[SHA256_DIGEST_LENGTH];
    unsigned int len;

    HMAC(EVP_sha256(), API_SECRET.c_str(), (int)API_SECRET.size(),
        (unsigned char*)combined.c_str(), combined.size(), hash, &len);

    std::string computed = ToHex(hash, SHA256_DIGEST_LENGTH);
    return ToUpper(computed) == ToUpper(hmac);
}

// ============================================================================
// AUTHENTICATION FUNCTIONS
// ============================================================================

json CGAuth::AuthLicense(const std::string& licenseKey, const std::string& hwid) {
    try {
        std::string requestId = GenerateRequestId();
        json params = {
            {"api_secret", API_SECRET},
            {"type", "license"},
            {"key", licenseKey},
            {"hwid", hwid},
            {"request_id", requestId},
            {"timestamp", std::to_string(std::time(nullptr))}
        };

        std::string encrypted = EncryptPayload(params);

        CURL* curl = curl_easy_init();
        char* encoded_key = curl_easy_escape(curl, API_KEY.c_str(), (int)API_KEY.size());
        char* encoded_payload = curl_easy_escape(curl, encrypted.c_str(), (int)encrypted.size());

        std::string postData = std::string("api_key=") + encoded_key +
            "&payload=" + encoded_payload;

        curl_free(encoded_key);
        curl_free(encoded_payload);

        std::string response;
        curl_easy_setopt(curl, CURLOPT_URL, API_URL.c_str());
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, postData.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);

        CURLcode res = curl_easy_perform(curl);
        curl_easy_cleanup(curl);

        if (res != CURLE_OK) throw std::runtime_error(curl_easy_strerror(res));

        json jsonResponse = json::parse(response);
        if (!jsonResponse.contains("data") || !jsonResponse.contains("hmac") || !jsonResponse.contains("timestamp"))
            throw std::runtime_error("Invalid response");
        
        std::string encData = jsonResponse["data"];
        std::string receivedHmac = jsonResponse["hmac"];
        long timestamp = jsonResponse["timestamp"];

        if (std::abs((long)std::time(nullptr) - timestamp) > 120) throw std::runtime_error("Expired");
        if (!VerifyHMAC(encData, receivedHmac, requestId)) throw std::runtime_error("HMAC failed");

        json result = json::parse(DecryptPayload(encData));
        if (result.contains("request_id") && result["request_id"] != requestId) throw std::runtime_error("ID mismatch");
        
        return result;
    }
    catch (const std::exception& e) {
        return json{ {"success", false}, {"error", e.what()} };
    }
}

json CGAuth::AuthUser(const std::string& username, const std::string& password, const std::string& hwid) {
    try {
        std::string requestId = GenerateRequestId();
        json params = {
            {"api_secret", API_SECRET},
            {"type", "user"},
            {"key", username},
            {"password", password},
            {"hwid", hwid},
            {"request_id", requestId},
            {"timestamp", std::to_string(std::time(nullptr))}
        };

        std::string encrypted = EncryptPayload(params);

        CURL* curl = curl_easy_init();
        char* encoded_key = curl_easy_escape(curl, API_KEY.c_str(), (int)API_KEY.size());
        char* encoded_payload = curl_easy_escape(curl, encrypted.c_str(), (int)encrypted.size());

        std::string postData = std::string("api_key=") + encoded_key +
            "&payload=" + encoded_payload;

        curl_free(encoded_key);
        curl_free(encoded_payload);

        std::string response;
        curl_easy_setopt(curl, CURLOPT_URL, API_URL.c_str());
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, postData.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);

        CURLcode res = curl_easy_perform(curl);
        curl_easy_cleanup(curl);

        if (res != CURLE_OK) throw std::runtime_error(curl_easy_strerror(res));

        json jsonResponse = json::parse(response);
        if (!jsonResponse.contains("data") || !jsonResponse.contains("hmac") || !jsonResponse.contains("timestamp"))
            throw std::runtime_error("Invalid response");
        
        std::string encData = jsonResponse["data"];
        std::string receivedHmac = jsonResponse["hmac"];
        long timestamp = jsonResponse["timestamp"];

        if (std::abs((long)std::time(nullptr) - timestamp) > 120) throw std::runtime_error("Expired");
        if (!VerifyHMAC(encData, receivedHmac, requestId)) throw std::runtime_error("HMAC failed");

        json result = json::parse(DecryptPayload(encData));
        if (result.contains("request_id") && result["request_id"] != requestId) throw std::runtime_error("ID mismatch");
        
        return result;
    }
    catch (const std::exception& e) {
        return json{ {"success", false}, {"error", e.what()} };
    }
}
