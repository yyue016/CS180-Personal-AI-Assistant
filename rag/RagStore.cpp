#include "RagStore.h"
#include "../include/json.hpp"

#include <fstream>
#include <algorithm>
#include <stdexcept>
#include <unordered_set>
#include <cmath>
#include <utility>

using json = nlohmann::json;
namespace fs = std::filesystem;

RagStore::RagStore(const std::string& path,const std::string& model,std::size_t dimension) : indexPath(path),
    chunksPath(indexPath / "chunks.json"),
    metaPath(indexPath / "meta.json"),
    embeddingModel(model),
    dimension(dimension) {

    if (dimension == 0 || model.empty()) {
        throw std::invalid_argument(
            "Empty model or Invalid dimension"
        );
    }

    fs::create_directories(indexPath);

    const bool hasChunks = fs::exists(chunksPath) && fs::file_size(chunksPath) > 0;
    const bool hasMeta = fs::exists(metaPath) && fs::file_size(metaPath) > 0;

    if (!hasChunks && !hasMeta) {
        // Missing or empty files: create a valid empty index.
        writeChunks({});
        saveMeta({});
    } else if (hasChunks && hasMeta) {
        checkCompatibility(model, dimension);
    } else {
        // One side missing/empty — reset to a consistent empty index.
        writeChunks({});
        saveMeta({});
    }
}

void RagStore::validateChunk(const Chunk& chunk) const {
    if (chunk.id.empty() ||
        chunk.docid.empty() ||
        chunk.text.empty()) {
        throw std::invalid_argument("Missing id or text.");
    }
    if (chunk.embedding.size() != dimension) {
        throw std::runtime_error("Mismatched dimension.");
    }
    double norm = 0.0;
    for (float value : chunk.embedding) {
        if (!std::isfinite(value)) {
            throw std::runtime_error(
                "Invalid embedding value."
            );
        }
        norm += static_cast<double>(value) * value;
    }
    if (norm == 0.0) {
        throw std::runtime_error( "Embedding cannot be a zero vector." );
    }
}

void RagStore::writeChunks( const std::vector<Chunk>& chunks) const {
    json data = json::array();
    for (const auto& chunk : chunks) {
        data.push_back({{"id", chunk.id}, {"docId", chunk.docid}, {"sourceName", chunk.sourcename}, {"category", chunk.category},  {"chunkIndex", chunk.chunkindex}, {"text", chunk.text},
            {"embedding", chunk.embedding}
        });
    }
    std::ofstream file(chunksPath);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open chunksPath file.");
    }
    file << data.dump();
    file.close();
    if (!file) {
        throw std::runtime_error( "Failed to write in chunksPath file.");
    }
}


std::vector<Chunk> RagStore::loadChunks() const {
    checkCompatibility(embeddingModel, dimension);
    std::ifstream file(chunksPath);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot read chunksPath file.");
    }
    json data;
    file >> data;
    if (!data.is_array()) {
        throw std::runtime_error("Invalid chunks JSON format.");
    }
    std::vector<Chunk> chunks;
    std::unordered_set<std::string> ids;
    std::unordered_set<std::string> docIds;
    for (const auto& item : data) {
        Chunk chunk{};
        chunk.id = item.at("id").get<std::string>();
        chunk.docid = item.at("docId").get<std::string>();
        chunk.sourcename = item.at("sourceName").get<std::string>();
        chunk.category = item.at("category") .get<decltype(chunk.category)>();
        chunk.chunkindex = item.at("chunkIndex") .get<decltype(chunk.chunkindex)>();
        chunk.text = item.at("text").get<std::string>();
        chunk.embedding = item.at("embedding") .get<std::vector<float>>();
        validateChunk(chunk);
        if (!ids.insert(chunk.id).second) {
            throw std::runtime_error("Duplicate chunk id.");
        }
        docIds.insert(chunk.docid);
        chunks.push_back(std::move(chunk));
    }
    indexMeta meta = loadMeta();
    if (meta.chunkcount != chunks.size() ||
        meta.documentcount != docIds.size()) {
        throw std::runtime_error("Index metadata count mismatch.");
    }

    return chunks;
}

void RagStore::saveMeta(const std::vector<Chunk>& chunks) const {

    std::unordered_set<std::string> docIds;
    for (const auto& chunk : chunks) {
        docIds.insert(chunk.docid);
    }

    json data = {{"embeddingModel", embeddingModel},{"dimension", dimension}, {"documentCount", docIds.size()}, {"chunkCount", chunks.size()}};
    std::ofstream file(metaPath);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open metaPath file.");
    }
    file << data.dump(4);
    file.close();
    if (!file) {
        throw std::runtime_error("Failed to close metaPath file.");
    }
}

indexMeta RagStore::loadMeta() const {
    std::ifstream file(metaPath);
    if (!file.is_open()) {
        throw std::runtime_error(
            "Cannot read metaPath file."
        );
    }
    json data;
    file >> data;
    indexMeta meta{};
    meta.embeddingModel = data.at("embeddingModel").get<std::string>();
    meta.dimension =data.at("dimension").get<decltype(meta.dimension)>();
    meta.documentcount =data.at("documentCount").get<decltype(meta.documentcount)>();
    meta.chunkcount =data.at("chunkCount").get<decltype(meta.chunkcount)>();
    return meta;
}

void RagStore::checkCompatibility(const std::string& model,std::size_t dimension) const {
    indexMeta meta = loadMeta();
    if (meta.embeddingModel != model) {
        throw std::runtime_error(
            "Mismatched embedding model."
        );
    }
    if (meta.dimension != dimension) {
        throw std::runtime_error(
            "Mismatched embedding dimension."
        );
    }
}

void RagStore::saveChunks(const std::vector<Chunk>& chunks) {
    if (chunks.empty()) {
        return;
    }
    std::unordered_set<std::string> incomingIds;
    for (const auto& chunk : chunks) {
        validateChunk(chunk);
        if (!incomingIds.insert(chunk.id).second) {
            throw std::runtime_error(
                "Duplicate incoming chunk id."
            );
        }
    }
    std::vector<Chunk> storedChunks = loadChunks();
    for (const auto& chunk : chunks) {
        auto it = std::find_if(
            storedChunks.begin(),
            storedChunks.end(),
            [&](const Chunk& existing) {
                return existing.id == chunk.id;
            }
        );
        if (it != storedChunks.end()) {
            *it = chunk;
        }
        else {
            storedChunks.push_back(chunk);
        }
    }

    if (storedChunks.size() > maxChunks) {
        throw std::runtime_error(
            "Maximum chunk count exceeded."
        );
    }
    writeChunks(storedChunks);
    saveMeta(storedChunks);
}

bool RagStore::deleteDocument(const std::string& docId) {
    std::vector<Chunk> chunks = loadChunks();
    std::size_t oldSize = chunks.size();
    chunks.erase(
        std::remove_if(chunks.begin(),chunks.end(),[&](const Chunk& chunk) {
                return chunk.docid == docId;
            }),
        chunks.end()
    );
    if (chunks.size() == oldSize) {
        return false;
    }
    writeChunks(chunks);
    saveMeta(chunks);
    return true;
}

void RagStore::clear() {
    writeChunks({});
    saveMeta({});
}