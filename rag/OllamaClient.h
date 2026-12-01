#pragma once
#include <string>
#include <vector>

class OllamaClient{
    private:
        std::string host;
        int port;
        std::string model;

    public:
        OllamaClient(const std::string& host = "127.0.0.1", int port = 11434, const std::string& model = "nomic-embed-text");
        bool isRunning();
        std::vector<float> embed(const std::string& text);
        std::string getModel() const;
        std::string chat(const std::string& chatModel, const std::string& prompt);
};