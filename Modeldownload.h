#pragma once

#include <string>
bool isOllamaInstalled();
bool refreshOllamaPath();
bool installOllama();
bool isOllamaRunning();
bool startOllama();
bool ensureOllamaReady(std::string* errorOut = nullptr);
bool pullModel(const std::string& modelName, std::string* errorOut = nullptr);