#include "RagIngest.h"

#include <algorithm>
#include <stdexcept>

RagIngest::RagIngest(OllamaClient& client,std::size_t chunksize,std::size_t overlap) : client(client), chunksize(chunksize), overlap(overlap) {
    if (chunksize == 0 || overlap >= chunksize) {
        throw std::invalid_argument("Invalid chunk size or overlap.");
    }
}

std::vector<Chunk> RagIngest::ingest(Document& doc) {
    if (doc.meta.id.empty()) {
        throw std::invalid_argument("Empty Document id.");
    }
    if (doc.text.empty()) {
        throw std::invalid_argument("Empty Document text.");
    }
    if (doc.text.size() > 512 * 1024) {
        throw std::invalid_argument("Document exceeds size limitation.");
    }
    std::vector<std::string> pieces = chunkText(doc.text);
    std::vector<Chunk> chunks;

    for (std::size_t i = 0; i < pieces.size(); i++) {
        Chunk chunk;
        chunk.id = doc.meta.id + "_chunk_" + std::to_string(i);
        chunk.docid = doc.meta.id;
        chunk.sourcename = doc.meta.name;
        chunk.category = doc.meta.category;
        chunk.chunkindex = i;
        chunk.text = pieces[i];
        chunk.embedding = client.embed("search_document: " + chunk.text);
        chunks.push_back(chunk);
    }
    doc.meta.chunkCount = chunks.size();
    return chunks;
}

std::vector<std::string> RagIngest::chunkText(const std::string& text) {
    std::vector<std::string> chunks;
    if (text.empty()) {
        return chunks;
    }
    std::size_t length = text.size();

    std::size_t start = 0;
    while (start < length) {
        std::size_t end = std::min(start + chunksize,length);
        std::string piece = text.substr(start, end-start);
        chunks.push_back(piece);
        if (end == length) {
            break;
        }
        start = end - overlap;
    }
    return chunks;
}