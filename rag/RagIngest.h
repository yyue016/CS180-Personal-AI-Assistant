#pragma once
#include "OllamaClient.h"
#include "RagTypes.h"

#include<string>
#include<vector>
#include<cstddef>
//stepsize = chunksize - overlap

class RagIngest{
    private:
        OllamaClient& client;
        std::size_t chunksize;
        std::size_t overlap;
    public:
        RagIngest(OllamaClient& client, std::size_t chunksize = 800, std::size_t overlap = 100);
        std::vector<std::string>chunkText(const std::string& text);
        std::vector<Chunk> ingest(Document& doc);

};