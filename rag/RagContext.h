#pragma once

#include "RagTypes.h"

#include <string>
#include <vector>
#include <cstddef>

class RagContext{
    public:
        RagContext(std::size_t maxContextLength = 6019);
        std::string buildContext(const std::vector<searchresult>& results) const;
        std::string buildPrompt(const std::string& question, const std::vector<searchresult>& result, const UserProfile& profile = {}) const;
    private:
        std::size_t maxContextLength;
};