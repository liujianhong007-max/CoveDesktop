#pragma once
#include "core/settings/file_store.h"
#include <string>
#include "core/dynamic_island/clipboard_policy.h"

namespace lume::shell {
struct IslandToolsSettings {
    bool clipboardEnabled = true;
    bool stashEnabled = true;
    int clipboardLimit = 20;
    dynamic_island::ClipboardPolicy policy{};
};

class IslandToolsPreferences final {
public:
    IslandToolsPreferences(settings::IFileStore&, const std::string& islandPreferencesPath);
    const IslandToolsSettings& Snapshot() const { return preferences_; }
    const std::string& Error() const { return error_; }
    // Failed writes preserve both the confirmed preferences and source file.
    bool Commit(const IslandToolsSettings&);
private:
    void Load();
    settings::IFileStore& files_;
    std::string path_;
    IslandToolsSettings preferences_;
    std::string error_;
};
}
