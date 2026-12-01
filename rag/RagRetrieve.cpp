#include "RagRetrieve.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

RagRetrieve::RagRetrieve(OllamaClient& client, RagStore& store): client(client),store(store), embeddingModel(client.getModel()) {
    indexMeta meta = store.loadMeta();
    store.checkCompatibility(embeddingModel, meta.dimension);
}

float RagRetrieve::cosineSimilarity( const std::vector<float>& a, const std::vector<float>& b) {
    if (a.empty() || a.size() != b.size()) {
        throw std::invalid_argument("Mismatched vector dimension.");
    }
    double dot = 0.0;
    double normA = 0.0;
    double normB = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (!std::isfinite(a[i]) ||!std::isfinite(b[i])) {
            throw std::invalid_argument("Invalid embedding value.");
        }
        dot += static_cast<double>(a[i]) * b[i];
        normA += static_cast<double>(a[i]) * a[i];
        normB += static_cast<double>(b[i]) * b[i];
    }

    if (normA == 0.0 || normB == 0.0) {
        throw std::invalid_argument("Embedding cannot be a zero vector.");
    }

    double score = dot / (std::sqrt(normA) * std::sqrt(normB));
    return static_cast<float>(std::clamp(score, -1.0, 1.0));
}


std::vector<searchresult> RagRetrieve::retrieve(const std::string& question, int topK, float minScore) {
    if (question.find_first_not_of(" \t\r\n") == std::string::npos) {
        throw std::invalid_argument("Empty question.");
    }
    if (topK <= 0) {
        throw std::invalid_argument("Invalid topK.");
    }
    if (!std::isfinite(minScore) || minScore < -1.0f || minScore > 1.0f) {
        throw std::invalid_argument("Invalid minimum score.");
    }
    std::vector<Chunk> chunks = store.loadChunks();
    if (chunks.empty()) {
        return {};
    }
    std::vector<float> queryEmbedding = client.embed("search_query: "+ question);
    store.checkCompatibility(embeddingModel, queryEmbedding.size());
    std::vector<searchresult> results;
    for (const auto& chunk : chunks) {
        float score = cosineSimilarity(queryEmbedding, chunk.embedding);
        if (score < minScore) {
            continue;
        }
        searchresult result{};
        result.chunkid = chunk.id;
        result.docid = chunk.docid;
        result.source = chunk.sourcename;
        result.category = chunk.category;
        result.snippet = chunk.text;
        result.score = score;
        results.push_back(std::move(result));
    }

    std::sort( results.begin(), results.end(), [](const searchresult& a, const searchresult& b) {
            if (a.score == b.score) {
                return a.chunkid < b.chunkid;
            }
            return a.score > b.score;
        }
    );

    if (results.size() > static_cast<std::size_t>(topK)) {
        results.resize(topK);
    }
    return results;
}