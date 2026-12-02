#pragma once
#include "RagTypes.h"
#include <string>

using namespace std;
class ProfileStore {
public:
    explicit ProfileStore(const std::string& path = "data/profile.json");

    void save(const UserProfile& profile) const;
    UserProfile load() const;

private:
    string profilePath;
};
