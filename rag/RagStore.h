#pragma once
#include "RagTypes.h"

#include <string>
#include <vector>
#include <filesystem>
#include <cstddef>

class RagStore{
    public:
        RagStore( const std::string& path = "data/index", const std::string& model = "nomic-embed-text", std::size_t dimension = 768);
        void saveChunks(const std::vector<Chunk>& chunks);
        std::vector<Chunk> loadChunks() const;
        indexMeta loadMeta() const;
        bool deleteDocument(const std::string& docId);
        void clear();
        void checkCompatibility(const std::string& model, std::size_t dimension) const;
    private:
        std::filesystem::path indexPath;
        std::filesystem::path chunksPath;
        std::filesystem::path metaPath;
        std::string embeddingModel;
        std::size_t dimension;
        static constexpr std::size_t maxChunks = 2000;
        void validateChunk(const Chunk& chunk) const;
        void writeChunks(const std::vector<Chunk>& chunks) const;
        void saveMeta(const std::vector<Chunk>& chunks) const;
};