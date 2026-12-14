#include "config.hpp"
#include "engine/engine.h"
#include "launcher/launcher.hpp"
#include "state.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace
{
    std::string NormalizePathLower(std::string p)
    {
        std::replace(p.begin(), p.end(), '/', '\\');
        while (p.size() > 3 && p.back() == '\\')
            p.pop_back();
        std::transform(p.begin(), p.end(), p.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return p;
    }

    bool IsForeignMissingUserProfilePath(const std::string &dir)
    {
        const char *userProfileEnv = std::getenv("USERPROFILE");
        if (!userProfileEnv || !userProfileEnv[0])
            return false;

        std::string normDir = NormalizePathLower(dir);
        std::string normProfile = NormalizePathLower(userProfileEnv);

        fs::path profilePath(normProfile);
        fs::path usersRoot = profilePath.parent_path(); // e.g. c:\users
        std::string usersPrefix = NormalizePathLower(usersRoot.string());
        if (usersPrefix.empty())
            return false;
        if (usersPrefix.back() != '\\')
            usersPrefix.push_back('\\');

        if (normDir.rfind(usersPrefix, 0) != 0)
            return false;

        // Extract the profile folder segment right after the Users root directory
        size_t nextSlash = normDir.find('\\', usersPrefix.size());
        std::string targetProfile = (nextSlash == std::string::npos)
                                        ? normDir
                                        : normDir.substr(0, nextSlash);

        if (targetProfile == normProfile)
            return false;

        // Points to another Windows user's folder (e.g. copied data.json from another PC)
        std::error_code ec;
        return !fs::exists(dir, ec);
    }

    bool IsGameDirUsable(const std::string &dir)
    {
        if (dir.empty())
            return false;
        if (IsForeignMissingUserProfilePath(dir))
            return false;

        std::error_code ec;
        if (!fs::exists(dir, ec))
        {
            fs::create_directories(dir, ec);
            if (ec || !fs::exists(dir, ec))
                return false;
        }
        if (!fs::is_directory(dir, ec))
            return false;

        // Verify write permissions with a tiny probe file
        fs::path probe = fs::path(dir) / ".nolan_write_test";
        std::ofstream testOut(probe, std::ios::trunc);
        if (!testOut.is_open())
            return false;
        testOut.close();
        fs::remove(probe, ec);
        return true;
    }
} // namespace

static std::string GetConfigFilePath()
{
    char path[MAX_PATH] = {0};
    DWORD length = GetModuleFileNameA(nullptr, path, MAX_PATH);
    if (length > 0)
    {
        fs::path exePath(path);
        return (exePath.parent_path() / "data.json").string();
    }
    return "data.json";
}

void SaveConfig()
{
    std::string filePath = GetConfigFilePath();
    std::ofstream file(filePath, std::ios::trunc);
    if (!file.is_open())
        return;

    // Store empty minecraftDirectory when using the default %APPDATA%\.minecraft
    // so copying the launcher folder to another PC never hardcodes a developer's username.
    std::string savedMcDir = g_Launcher.minecraftDirectory;
    std::string defaultMcDir = MinecraftLauncher::GetDefaultMinecraftDir();
    if (NormalizePathLower(savedMcDir) == NormalizePathLower(defaultMcDir))
    {
        savedMcDir.clear();
    }

    json cfg = {
        {"username", g_Launcher.username},
        {"profileName", g_Launcher.profileName},
        {"accountType", g_Launcher.accountType},
        {"isOnlineMode", g_Launcher.isOnlineMode},
        {"closeAfterLaunch", g_Launcher.closeAfterLaunch},
        {"checkForUpdates", g_Launcher.checkForUpdates},
        {"useSystemLanguage", g_Launcher.useSystemLanguage},
        {"showSnapshots", g_Launcher.showSnapshots},
        {"isolateModdedDirs", g_Launcher.isolateModdedDirs},
        {"powerSavingMode", g_Launcher.powerSavingMode},
        {"vsyncEnabled", g_Launcher.vsyncEnabled},
        {"captureGameLogs", g_Launcher.captureGameLogs},
        {"ramAllocation", g_Launcher.ramAllocation},
        {"minecraftDirectory", savedMcDir},
        {"customJavaPath", g_Launcher.customJavaPath},
        {"customJvmArgs", g_Launcher.customJvmArgs},
        {"selectedVersion", g_Launcher.selectedVersion},
        {"selectedVersionId", g_Launcher.selectedVersionId}
    };

    file << cfg.dump(2) << "\n";
}

void LoadConfig()
{
    std::string filePath = GetConfigFilePath();
    std::ifstream file(filePath);
    if (!file.is_open())
        return;

    json cfg = json::parse(file, nullptr, false);
    file.close();
    if (!cfg.is_object())
        return;

    auto copyStr = [&](const char *key, char *dst, size_t dstSize) {
        if (cfg.contains(key) && cfg[key].is_string())
        {
            std::string val = cfg[key].get<std::string>();
            if (!val.empty())
            {
                std::strncpy(dst, val.c_str(), dstSize - 1);
                dst[dstSize - 1] = '\0';
            }
        }
    };

    copyStr("username", g_Launcher.username, sizeof(g_Launcher.username));
    copyStr("profileName", g_Launcher.profileName, sizeof(g_Launcher.profileName));
    copyStr("accountType", g_Launcher.accountType, sizeof(g_Launcher.accountType));
    copyStr("customJvmArgs", g_Launcher.customJvmArgs, sizeof(g_Launcher.customJvmArgs));

    // Validate minecraftDirectory before adopting it; fall back to this PC's %APPDATA%\.minecraft
    if (cfg.contains("minecraftDirectory") && cfg["minecraftDirectory"].is_string())
    {
        std::string savedDir = cfg["minecraftDirectory"].get<std::string>();
        if (!savedDir.empty())
        {
            if (IsGameDirUsable(savedDir))
            {
                std::strncpy(g_Launcher.minecraftDirectory, savedDir.c_str(), sizeof(g_Launcher.minecraftDirectory) - 1);
                g_Launcher.minecraftDirectory[sizeof(g_Launcher.minecraftDirectory) - 1] = '\0';
            }
            else
            {
                std::string fallbackDir = MinecraftLauncher::GetDefaultMinecraftDir();
                std::strncpy(g_Launcher.minecraftDirectory, fallbackDir.c_str(), sizeof(g_Launcher.minecraftDirectory) - 1);
                g_Launcher.minecraftDirectory[sizeof(g_Launcher.minecraftDirectory) - 1] = '\0';
                g_Launcher.AppendLog("[Launcher] Saved game directory unavailable (" + savedDir + "), using " + fallbackDir);
            }
        }
    }

    // Only adopt customJavaPath if the executable actually exists on this device
    if (cfg.contains("customJavaPath") && cfg["customJavaPath"].is_string())
    {
        std::string savedJava = cfg["customJavaPath"].get<std::string>();
        std::error_code ec;
        if (!savedJava.empty() && fs::exists(savedJava, ec) && !fs::is_directory(savedJava, ec))
        {
            std::strncpy(g_Launcher.customJavaPath, savedJava.c_str(), sizeof(g_Launcher.customJavaPath) - 1);
            g_Launcher.customJavaPath[sizeof(g_Launcher.customJavaPath) - 1] = '\0';
        }
    }

    g_Launcher.isOnlineMode = cfg.value("isOnlineMode", g_Launcher.isOnlineMode);
    g_Launcher.closeAfterLaunch = cfg.value("closeAfterLaunch", g_Launcher.closeAfterLaunch);
    g_Launcher.checkForUpdates = cfg.value("checkForUpdates", g_Launcher.checkForUpdates);
    g_Launcher.useSystemLanguage = cfg.value("useSystemLanguage", g_Launcher.useSystemLanguage);
    g_Launcher.showSnapshots = cfg.value("showSnapshots", g_Launcher.showSnapshots);
    g_Launcher.isolateModdedDirs = cfg.value("isolateModdedDirs", g_Launcher.isolateModdedDirs);
    g_Launcher.powerSavingMode = cfg.value("powerSavingMode", g_Launcher.powerSavingMode);
    g_Launcher.vsyncEnabled = cfg.value("vsyncEnabled", g_Launcher.vsyncEnabled);
    g_Launcher.captureGameLogs = cfg.value("captureGameLogs", g_Launcher.captureGameLogs);

    g_Launcher.ramAllocation = cfg.value("ramAllocation", g_Launcher.ramAllocation);
    g_Launcher.selectedVersion = cfg.value("selectedVersion", g_Launcher.selectedVersion);
    g_Launcher.selectedVersionId = cfg.value("selectedVersionId", g_Launcher.selectedVersionId);

    OLIA_ENGINE::SetPowerSaving(g_Launcher.powerSavingMode);
    OLIA_ENGINE::SetVSync(g_Launcher.vsyncEnabled);
}
