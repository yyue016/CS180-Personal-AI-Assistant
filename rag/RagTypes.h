#pragma once

#include<string>
#include<vector>
#include<cstddef>

struct DocumentMeta{
    std::string id;
    std::string name;
    std::string category;
    std::string entertime;
    std::size_t chunkCount = 0;
};

struct Document{
    DocumentMeta meta;
    std::string text;
};

struct Chunk{
    std::string id;
    std::string docid;
    std::string sourcename;
    std::string category;
    std::size_t chunkindex = 0;
    std::string text;
    std::vector<float> embedding;
};

struct searchresult{
    std::string chunkid;
    std::string docid;
    std::string source;
    std::string category;
    std::string snippet;
    float score = 0.0f;
};

struct indexMeta{
    std::string embeddingModel = "nomic-embed-text";
    std::size_t dimension = 0;
    std::size_t documentcount = 0;
    std::size_t chunkcount = 0;
};

struct UserProfile {
    std::string displayName;
    std::string language;
    std::string responseTone;
    std::string answerLength;
    std::string examplePreferences;
};
