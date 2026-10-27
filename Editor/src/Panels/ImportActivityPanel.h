#pragma once

#include <string>

namespace Conqueror::Editor
{
    // Import Activity window (Unity Window > Analysis > Import Activity): assets loaded / reloaded from disk,
    // importer, duration and result; search, errors only, sort by slowest.
    class ImportActivityPanel
    {
    public:
        void OnImGuiRender(bool* open);
        void SetFilter(const std::string& filter);

    private:
        char m_Filter[256] = {};
        bool m_OnlyFailed = false;
        bool m_SortBySlowest = false;
    };
}
