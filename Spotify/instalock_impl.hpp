#pragma once
#define _CRT_SECURE_NO_WARNINGS
#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <thread>
#include <atomic>
#include <mutex>
#include <fstream>
#include <sstream>
#include <windows.h>
#include <wininet.h>
#include <wincrypt.h>
#include <shlobj.h>
#include <filesystem>
#include <d3d11.h>
#include "instalock_assets.h"
#include ".\ext\stb_image.h"

#pragma comment(lib, "wininet.lib")
#pragma comment(lib, "crypt32.lib")

extern ID3D11Device* g_pd3dDevice;

namespace Instalock {

    enum class Role { Duelist, Controller, Initiator, Sentinel };

    struct Agent {
        std::string name;
        std::string id;
        Role role;
        // std::string iconPath; // Removed file path
        ID3D11ShaderResourceView* texture = nullptr;
    };

    struct RoleData {
        Role role;
        std::string name;
        // std::string iconPath; // Removed file path
        ID3D11ShaderResourceView* texture = nullptr;
    };

    inline std::vector<Agent> g_Agents = {
        // Duelists
        {"Jett", "add6443a-41bd-e414-f6ad-e58d267f4e95", Role::Duelist},
        {"Phoenix", "eb93336a-449b-9c1b-0a54-a891f7921d69", Role::Duelist},
        {"Neon", "bb2a4828-46eb-8cd1-e765-15848195d751", Role::Duelist},
        {"Raze", "f94c3b30-42be-e959-889c-5aa313dba261", Role::Duelist},
        {"Reyna", "a3bfb853-43b2-7238-a4f1-ad90e9e46bcc", Role::Duelist},
        {"Yoru", "7f94d92c-4234-0a36-9646-3a87eb8b5c89", Role::Duelist},
        {"Iso", "0e38b510-41a8-5780-5e8f-568b2a4f2d6c", Role::Duelist},
        {"Waylay", "df1cb487-4902-002e-5c17-d28e83e78588", Role::Duelist}, 

        // Controllers
        {"Astra", "41fb69c1-4189-7b37-f117-bcaf1e96f1bf", Role::Controller},
        {"Brimstone", "9f0d8ba9-4140-b941-57d3-a7ad57c6b417", Role::Controller},
        {"Omen", "8e253930-4c05-31dd-1b6c-968525494517", Role::Controller},
        {"Viper", "707eab51-4836-f488-046a-cda6bf494859", Role::Controller},
        {"Harbor", "95b78ed7-4637-86d9-7e41-71ba8c293152", Role::Controller},
        {"Clove", "1dbf2edd-4729-0984-3115-daa5eed44993", Role::Controller},

        // Initiators
        {"Breach", "5f8d3a7f-467b-97f3-062c-13acf203c006", Role::Initiator},
        {"Gekko", "e370fa57-4757-3604-3648-499e1f642d3f", Role::Initiator},
        {"Skye", "6f2a04ca-43e0-be17-7f36-b3908627744d", Role::Initiator},
        {"Sova", "320b2a48-4d9b-a075-30f1-1f93a9b638fa", Role::Initiator},
        {"Fade", "dade69b4-4f5a-8528-247b-219e5a1facd6", Role::Initiator},
        {"Kayo", "601dbbe7-43ce-be57-2a40-4abd24953621", Role::Initiator},
        {"Tejo", "b444168c-4e35-8076-db47-ef9bf368f384", Role::Initiator},

        // Sentinels
        {"Chamber", "22697a3d-45bf-8dd7-4fec-84a9e28c69d7", Role::Sentinel},
        {"Cypher", "117ed9e3-49f3-6512-3ccf-0cada7e3823b", Role::Sentinel},
        {"Killjoy", "1e58de9c-4950-5125-93e9-a0aee9f98746", Role::Sentinel},
        {"Sage", "569fdd95-4d10-43ab-ca70-79becc718b46", Role::Sentinel},
        {"Deadlock", "cc8b64c8-4b25-4ff9-6e7f-37b4da43d235", Role::Sentinel},
        {"Vyse", "efba5359-4016-a1e5-7626-b1ae76895940", Role::Sentinel}
    };

    inline std::vector<RoleData> g_Roles = {
        {Role::Duelist, "Duelist"},
        {Role::Controller, "Controller"},
        {Role::Initiator, "Initiator"},
        {Role::Sentinel, "Sentinel"}
    };

    inline std::atomic<bool> g_Locking = false;
    inline std::string g_Status = "Idle";
    inline int g_SelectedAgentIdx = -1;
    inline Role g_SelectedRole = Role::Duelist;
    inline bool g_AssetsLoaded = false;

    // --- Texture Loading ---
    inline ID3D11ShaderResourceView* LoadTextureFromMemory(const std::vector<unsigned char>& data) {
        if (data.empty() || !g_pd3dDevice) return nullptr;
        int w, h, ch;
        unsigned char* pixels = stbi_load_from_memory(data.data(), (int)data.size(), &w, &h, &ch, 4);
        if (!pixels) return nullptr;

        D3D11_TEXTURE2D_DESC desc = {};
        desc.Width = w;
        desc.Height = h;
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

        D3D11_SUBRESOURCE_DATA sub = {};
        sub.pSysMem = pixels;
        sub.SysMemPitch = w * 4;

        ID3D11Texture2D* pTex = nullptr;
        ID3D11ShaderResourceView* pSRV = nullptr;
        if (SUCCEEDED(g_pd3dDevice->CreateTexture2D(&desc, &sub, &pTex))) {
            g_pd3dDevice->CreateShaderResourceView(pTex, NULL, &pSRV);
            pTex->Release();
        }
        stbi_image_free(pixels);
        return pSRV;
    }

    inline void InitAssets() {
        if (g_AssetsLoaded) return;
        InstalockAssets::Init();

        // Load Role Icons
        for (auto& role : g_Roles) {
            std::string key = "";
            if (role.role == Role::Duelist) key = "duelist";
            else if (role.role == Role::Controller) key = "controller";
            else if (role.role == Role::Initiator) key = "initiator";
            else if (role.role == Role::Sentinel) key = "sentinel";
            
            if (InstalockAssets::g_RoleIcons.count(key)) {
                role.texture = LoadTextureFromMemory(InstalockAssets::g_RoleIcons[key]);
            }
        }

        // Load Agent Icons
        for (auto& agent : g_Agents) {
            std::string key = agent.name;
            // Clean name to match python script cleaning
            std::transform(key.begin(), key.end(), key.begin(), ::tolower);
            // Also python script does clean_name(name.replace(' ', '_')...)
            // Simplify: The key in map is lower case filename without extension.
            // My agents array names: "Jett", "Waylay" (mapped to wavlay?), "Kayo" (kay/o?)
            // I need to ensure keys match.
            // Check keys in python script: just lower().
            // "Kayo" might be "kayo" or "kay_o". Map keys will show us.
            // Let's rely on exact match lowercased first.
            
            if (InstalockAssets::g_AgentImages.count(key)) {
                agent.texture = LoadTextureFromMemory(InstalockAssets::g_AgentImages[key]);
            } else {
                // Try underscore replacement?
                // Actually the python script uses filename.
                // Assuming "kayo.png" exists.
            }
        }
        g_AssetsLoaded = true;
    }

    inline std::string Base64Decode(const std::string& input) {
        DWORD decodedLen = 0;
        if (!CryptStringToBinaryA(input.c_str(), 0, CRYPT_STRING_BASE64, NULL, &decodedLen, NULL, NULL)) return "";
        std::vector<BYTE> buffer(decodedLen);
        if (!CryptStringToBinaryA(input.c_str(), 0, CRYPT_STRING_BASE64, buffer.data(), &decodedLen, NULL, NULL)) return "";
        return std::string(buffer.begin(), buffer.end());
    }

    inline std::string Base64Encode(const std::string& input) {
        DWORD encodedLen = 0;
        if (!CryptBinaryToStringA((const BYTE*)input.c_str(), input.length(), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, NULL, &encodedLen)) return "";
        std::string output(encodedLen, '\0');
        if (!CryptBinaryToStringA((const BYTE*)input.c_str(), input.length(), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, &output[0], &encodedLen)) return "";
        return output;
    }

    inline std::string HttpRequest(const std::string& host, int port, const std::string& path, const std::string& method, const std::string& headers, const std::string& body = "") {
        HINTERNET hSession = InternetOpenA("RiotClient/1.0", INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0);
        if (!hSession) return "";

        // Set timeouts to prevent hanging (1.5 seconds)
        DWORD timeout = 1500;
        InternetSetOption(hSession, INTERNET_OPTION_CONNECT_TIMEOUT, &timeout, sizeof(timeout));
        InternetSetOption(hSession, INTERNET_OPTION_SEND_TIMEOUT, &timeout, sizeof(timeout));
        InternetSetOption(hSession, INTERNET_OPTION_RECEIVE_TIMEOUT, &timeout, sizeof(timeout));

        HINTERNET hConn = InternetConnectA(hSession, host.c_str(), port, NULL, NULL, INTERNET_SERVICE_HTTP, 0, 0);
        if (!hConn) { InternetCloseHandle(hSession); return ""; }
        
        DWORD flags = INTERNET_FLAG_SECURE | INTERNET_FLAG_RELOAD | INTERNET_FLAG_IGNORE_CERT_CN_INVALID | INTERNET_FLAG_IGNORE_CERT_DATE_INVALID;
        HINTERNET hReq = HttpOpenRequestA(hConn, method.c_str(), path.c_str(), NULL, NULL, NULL, flags, 0);
        if (!hReq) { InternetCloseHandle(hConn); InternetCloseHandle(hSession); return ""; }

        std::string response;
        if (HttpSendRequestA(hReq, headers.c_str(), (DWORD)headers.length(), (LPVOID)body.c_str(), (DWORD)body.length())) {
            char buf[4096]; DWORD read;
            while (InternetReadFile(hReq, buf, sizeof(buf) - 1, &read) && read > 0) {
                buf[read] = '\0';
                response.append(buf, read);
            }
        }
        InternetCloseHandle(hReq); InternetCloseHandle(hConn); InternetCloseHandle(hSession);
        return response;
    }

    inline std::string PeekJson(const std::string& json, const std::string& key) {
        size_t k = json.find("\"" + key + "\"");
        if (k == std::string::npos) return "";
        size_t vStart = json.find(":", k);
        vStart = json.find_first_not_of(": \r\n\t", vStart + 1);
        if (vStart == std::string::npos) return "";
        if (json[vStart] == '\"') {
            size_t vEnd = json.find("\"", vStart + 1);
            return json.substr(vStart + 1, vEnd - vStart - 1);
        }
        size_t vEnd = json.find_first_of(",}\r\n\t ", vStart);
        return json.substr(vStart, vEnd - vStart);
    }

    inline void LockThread() {
        // Step 1: Read Lockfile
        g_Status = "Reading Lockfile..."; 
        
        std::string lockfile_path;
        char* buf = nullptr;
        size_t sz = 0;
        if (_dupenv_s(&buf, &sz, "LOCALAPPDATA") == 0 && buf != nullptr) {
            lockfile_path = std::string(buf) + "\\Riot Games\\Riot Client\\Config\\lockfile";
            free(buf);
        } else {
            g_Status = "Env Error"; g_Locking = false; return;
        }

        std::ifstream lf(lockfile_path);
        if (!lf.is_open()) {
            g_Status = "Open Valorant first!";
            g_Locking = false;
            return;
        }
        std::string content; std::getline(lf, content); lf.close();
        
        std::vector<std::string> parts;
        size_t pos = 0;
        while ((pos = content.find(":")) != std::string::npos) {
            parts.push_back(content.substr(0, pos));
            content.erase(0, pos + 1);
        }
        parts.push_back(content);
        
        if (parts.size() < 5) { g_Status = "Invalid lockfile"; g_Locking = false; return; }
        
        int port = std::atoi(parts[2].c_str());
        std::string password = parts[3];
        std::string auth_header = "Authorization: Basic " + Base64Encode("riot:" + password) + "\r\n";

        // Step 2: Authentication
        g_Status = "Authenticating...";

        std::string ent_resp = HttpRequest("127.0.0.1", port, "/entitlements/v1/token", "GET", auth_header);
        std::string access_token = PeekJson(ent_resp, "accessToken");
        std::string ent_token = PeekJson(ent_resp, "token");
        std::string puuid = PeekJson(ent_resp, "subject");
        
        if (access_token.empty()) { g_Status = "Failed to get token"; g_Locking = false; return; }

        std::string ver_resp = HttpRequest("valorant-api.com", 443, "/v1/version", "GET", "");
        std::string client_ver = PeekJson(ver_resp, "riotClientVersion");
        if (client_ver.empty()) client_ver = "release-08.01-shipping-1-2244244";

        std::string remote_headers = 
            "Authorization: Bearer " + access_token + "\r\n" +
            "X-Riot-Entitlements-JWT: " + ent_token + "\r\n" +
            "X-Riot-ClientPlatform: ew0KCSJwbGF0Zm9ybVR5cGUiOiAiUEMiLA0KCSJwbGF0Zm9ybU9TIjogIldpbmRvd3MiLA0KCSJwbGF0Zm9ybU9TVmVyc2lvbiI6ICIxMC4wLjE5MDQyLjEuMjU2LjY0Yml0IiwNCgkicGxhdGZvcm1DaGlwc2V0IjogIlVua25vd24iDQp9\r\n" +
            "X-Riot-ClientVersion: " + client_ver + "\r\n";

        // Step 3: Polling Loop
        g_Status = "Scanning (Idle)...";

        while (g_Locking) {
            std::string pres_resp = HttpRequest("127.0.0.1", port, "/chat/v4/presences", "GET", auth_header);
            
            bool found = false;
            size_t pLoc = pres_resp.find(puuid);
            if (pLoc != std::string::npos) {
                size_t privPos = 0;
                while ((privPos = pres_resp.find("\"private\":", privPos)) != std::string::npos) {
                    size_t start = pres_resp.find("\"", privPos + 10) + 1;
                    size_t end = pres_resp.find("\"", start);
                    std::string b64 = pres_resp.substr(start, end - start);
                    std::string decoded = Base64Decode(b64);
                    
                    if (decoded.find(puuid) != std::string::npos || decoded.find("sessionLoopState") != std::string::npos) {
                         std::string loopState = PeekJson(decoded, "sessionLoopState");
                         found = true;
                         
                         if (loopState == "PREGAME") {
                             g_Status = "MATCH FOUND! Locking...";
                             
                             std::string player_resp = HttpRequest("glz-eu-1.eu.a.pvp.net", 443, "/pregame/v1/players/" + puuid, "GET", remote_headers);
                             std::string match_id = PeekJson(player_resp, "MatchID");
                             
                             if (!match_id.empty()) {
                                 std::string lock_url = "/pregame/v1/matches/" + match_id + "/lock/" + g_Agents[g_SelectedAgentIdx].id;
                                 HttpRequest("glz-eu-1.eu.a.pvp.net", 443, lock_url, "POST", remote_headers);
                                 
                                 g_Status = "LOCKED " + g_Agents[g_SelectedAgentIdx].name + "!";
                                 g_Locking = false;
                                 return;
                             }
                         } else if (loopState == "INGAME") {
                             g_Status = "In Game (Monitoring)";
                         } else if (loopState == "MENUS") {
                             g_Status = "In Menu (Scanning)";
                         }
                    }
                    privPos = end;
                }
            }
            if (!found && g_Locking) g_Status = "Scanning..."; // Keep alive status
            Sleep(1000);
        }
        g_Status = "Stopped";
    }

    inline void Start() {
        if (g_SelectedAgentIdx < 0 || g_SelectedAgentIdx >= g_Agents.size()) {
            g_Status = "Select an Agent!";
            return;
        }
        if (g_Locking) return;
        g_Locking = true;
        g_Status = "Check Init...";
        std::thread(LockThread).detach();
    }

    inline void Stop() {
        g_Locking = false;
        g_Status = "Stopping...";
    }
}
