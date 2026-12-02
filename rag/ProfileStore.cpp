#include "ProfileStore.h"
#include "../include/json.hpp"
#include <filesystem>
#include <fstream>
#include <stdexcept>

using json = nlohmann::json;
namespace fs = std::filesystem;

ProfileStore::ProfileStore(const std::string& path) : profilePath(path) {
    fs::create_directories(fs::path(profilePath).parent_path());
}

void ProfileStore::save(const UserProfile& profile) const {
    json data = {
        {"displayName", profile.displayName},
        {"language", profile.language},
        {"responseTone", profile.responseTone},
        {"answerLength", profile.answerLength},
        {"examplePreferences", profile.examplePreferences}
    };

    std::ofstream file(profilePath);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot write profile file.");
    }
    file << data.dump(4);
}

UserProfile ProfileStore::load() const {
    UserProfile profile;
    if (!fs::exists(profilePath)) {
        return profile;
    }

    std::ifstream file(profilePath);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot read profile file.");
    }

    json data;
    file >> data;
    profile.displayName = data.value("displayName", "");
    profile.language = data.value("language", "");
    profile.responseTone = data.value("responseTone", "");
    profile.answerLength = data.value("answerLength", "");
    profile.examplePreferences = data.value("examplePreferences", "");
    return profile;
}
