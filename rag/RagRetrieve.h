#pragma once

#include "RagTypes.h"
#include "OllamaClient.h"
#include "RagStore.h"

#include <string>
#include <vector>

class RagRetrieve {
    public:
        RagRetrieve(OllamaClient& client,RagStore& store);
        std::vector<searchresult> retrieve( const std::string& question, int topK = 3, float minScore = 0.35f);
        static float cosineSimilarity( const std::vector<float>& a, const std::vector<float>& b);
    private:
        OllamaClient& client;
        RagStore& store;
        std::string embeddingModel;
    };