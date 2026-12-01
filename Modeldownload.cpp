
#include "Modeldownload.h"
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

using namespace std;

namespace {
    mutex setupMutex;
    bool commandrunning(const string& cmd, bool showError = true) {
        int ret = system(cmd.c_str());
        if (ret != 0) {
            if (showError) {
                cerr << "Command failed, return "
                     << ret << endl;
            }
            return false;
        }
        return true;
    }

    bool refreshPathInternal() {
        const char* localAppData = getenv("LOCALAPPDATA");
        if (!localAppData) {
            return false;
        }
        string ollamaDir =  string(localAppData) + "\\Programs\\Ollama";
        string ollamaExe = ollamaDir + "\\ollama.exe";
        if (!filesystem::exists(ollamaExe)) {
            return false;
        }
        const char* oldPath = getenv("PATH");
        string newPath = ollamaDir + ";" + (oldPath ? oldPath : "");
        return _putenv_s("PATH", newPath.c_str()) == 0;
    }

    bool checkInstalledInternal() {
        if (commandrunning( "where.exe ollama > NUL 2>&1", false)) {
            return true;
        }
        if (!refreshPathInternal()) {
            return false;
        }
        return commandrunning("where.exe ollama > NUL 2>&1", false);
    }
}

bool refreshOllamaPath() {
    lock_guard<mutex> lock(setupMutex);
    return refreshPathInternal();
}

bool isOllamaInstalled() {
    lock_guard<mutex> lock(setupMutex);
    return checkInstalledInternal();
}

bool installOllama() {
    lock_guard<mutex> lock(setupMutex);
    if (checkInstalledInternal()) {
        return true;
    }
    cout << "Start installing Ollama." << endl;
    string installCommand =
        "powershell -NoProfile -Command "
        "\"$ErrorActionPreference='Stop'; "
        "$p=Join-Path $env:TEMP 'ollama-install.ps1'; "
        "Invoke-WebRequest -UseBasicParsing "
        "https://ollama.com/install.ps1 -OutFile $p; "
        "& $p\"";
    if (!commandrunning(installCommand)) {
        return false;
    }
    if (!checkInstalledInternal()) {
        return false;
    }
    cout << "Ollama installed successfully." << endl;
    return true;
}

bool isOllamaRunning() {
    return commandrunning(
        "curl.exe -fsS --max-time 3 -o NUL "
        "http://127.0.0.1:11434/api/tags 2>NUL",
        false
    );
}

bool startOllama() {
    lock_guard<mutex> lock(setupMutex);
    if (isOllamaRunning()) {
        return true;
    }
    if (!checkInstalledInternal()) {
        return false;
    }
    cout << "Starting Ollama service." << endl;
    if (!commandrunning("start \"\" ollama serve")) {
        return false;
    }
    for (int i = 0; i < 30; i++) {
        if (isOllamaRunning()) {
            cout << "[Ollama] Service is ready." << endl;
            return true;
        }
        this_thread::sleep_for(chrono::seconds(1));
    }
    return false;
}

namespace {
    bool isSafeModelName(const string& name) {
        if (name.empty() || name.size() > 64) {
            return false;
        }
        for (unsigned char c : name) {
            if (!(isalnum(c) || c == ':' || c == '.' || c == '-' || c == '_')) {
                return false;
            }
        }
        return true;
    }
    void setError(string* errorOut, const string& message) {
        if (errorOut) {
            *errorOut = message;
        }
    }
}

bool ensureOllamaReady(string* errorOut) {
    if (!isOllamaInstalled()) {
        cout << "Ollama Not installed" << endl;
        if (!installOllama()) {
            setError(errorOut, "Failed to install Ollama");
            return false;
        }
    }

    if (!isOllamaRunning()) {
        cout << "Ollama Service not running." << endl;
        if (!startOllama()) {
            setError(errorOut, "Failed to start Ollama service");
            return false;
        }
    }

    return true;
}

bool pullModel(const string& modelName, string* errorOut) {
    if (!isSafeModelName(modelName)) {
        setError(errorOut, "Invalid model name");
        return false;
    }

    if (!ensureOllamaReady(errorOut)) {
        return false;
    }

    cout << "Ollama Pulling model: " << modelName << endl;
    const string cmd = "ollama pull " + modelName;
    if (!commandrunning(cmd)) {
        setError(errorOut, "Model download failed: " + modelName);
        return false;
    }

    cout << "Model ready: " << modelName << endl;
    return true;
}
