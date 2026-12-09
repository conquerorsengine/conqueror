#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <string>

namespace Conqueror
{
    // The counterpart of Unity PlayerPrefs: a persistent key / value store per user (high scores, settings
    // ...). File: <GetPersistentDataPath()>/prefs.yaml. Changes are written when Save() is called, when
    // the game stops and when the application closes (atomic: a temporary file + rename).
    class CQ_API PlayerPrefs
    {
    public:
        static void SetInt(const std::string& key, int64_t value);
        static void SetFloat(const std::string& key, double value);
        static void SetString(const std::string& key, const std::string& value);

        static int64_t GetInt(const std::string& key, int64_t defaultValue = 0);
        static double GetFloat(const std::string& key, double defaultValue = 0.0);
        static std::string GetString(const std::string& key, const std::string& defaultValue = "");

        static bool HasKey(const std::string& key);
        static void DeleteKey(const std::string& key);
        static void DeleteAll();

        // Write to disk if there are changes; success (true if there are no changes)
        static bool Save();

        // Game data folder: <user data directory>/<Organization>/<Product> (created if missing). Linux:
        // $XDG_DATA_HOME or ~/.local/share, Windows: %APPDATA%, macOS: ~/Library/Application Support
        static std::string GetPersistentDataPath();
    };
}
