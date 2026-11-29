
#include "Modeldownload.h"
#include <iostream>
#include <cstdlib>
#include <string>
#include <filesystem>
#include <thread>
#include <chrono>
#include <mutex>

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
        return commandrunning(
            "where.exe ollama > NUL 2>&1", false);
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
    cout << "[Ollama] Starting installation..." << endl;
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
    cout << "[Ollama] Installed successfully." << endl;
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
    cout << "[Ollama] Starting service..." << endl;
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
