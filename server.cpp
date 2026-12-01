#include "include/httplib.h"
#include "include/json.hpp"
#include "ModelRecommendation.h"
#include "Modeldownload.h"
#include "DesktopWindow.h"
#include <chrono>
#include <iostream>
#include <thread>

using namespace std;
using json = nlohmann::json;

int main() {
    httplib::Server server;

    server.Get("/api/health",[](const httplib::Request& req, httplib::Response& res) {
            json result = {{"status", "success"},{"message", "Backend is running"}};
            res.set_content(result.dump(), "application/json");
    });

    server.Get("/api/hardware",[](const httplib::Request& req, httplib::Response& res) {
            HardwareInfo hardware = detectHardware();
            json result = {{"totalRAM", hardware.totalRAM},{"availableRAM", hardware.availableRAM}};
            res.set_content(result.dump(), "application/json");
    });

    server.Get("/api/models", [](const httplib::Request& req, httplib::Response& res){
        HardwareInfo hardware = detectHardware();
        auto models = getModels();
        json result = json::array();

        for(const auto& model : models){
            auto compatibility = checkCompatibility(hardware, model);
            result.push_back({{"name", model.name}, {"responseTime", model.responseTime} , {"peakRAM", model.peakRAM}, {"peakVRAM", model.peakVRAM}, {"suggestedRAM", model.suggestedRAM}, {"compatibility", compatibilityLabel(compatibility)}});
        }
            res.set_content(result.dump(),"application/json");
    });

    server.Get("/api/ollama/status",[](const httplib::Request& req,httplib::Response& res) {
            bool installed = isOllamaInstalled();
            bool running = isOllamaRunning();
            json result = {{"installed", installed}, {"running", running}};
            res.set_content(result.dump(),"application/json");
    });

    server.Post("/api/ollama/install",[](const httplib::Request& req,httplib::Response& res) {
            if (!installOllama()) {
                res.status = 500;
                res.set_content( R"({"error":"Ollama installation failed"})","application/json"
                );
                return;
            }
            bool running = startOllama();
            json result = {{"installed", true},{"running", running}};
            res.set_content(result.dump(),"application/json");
    });

    server.set_logger([](const httplib::Request& req, const httplib::Response& res) {
        cout << "[Backend] " << req.method << " " << req.path << " -> " << res.status << endl; 
    });

    server.Post("/api/ollama/start",[](const httplib::Request& req, httplib::Response& res) {
        bool running = startOllama();
        if (!running) {
            res.status = 503;
        }
        json result = {
            {"running", running}
        };
        res.set_content(result.dump(),"application/json");
    });

    // Install Ollama if needed
    server.Post("/api/ollama/pull", [](const httplib::Request& req, httplib::Response& res) {
        string modelName;
        try {
            const json body = json::parse(req.body.empty() ? "{}" : req.body);
            if (body.contains("model") && body["model"].is_string()) {
                modelName = body["model"].get<string>();
            }
        } catch (...) {
            res.status = 400;
            res.set_content(R"({"error":"Invalid JSON body"})", "application/json");
            return;
        }

        if (modelName.empty()) {
            res.status = 400;
            res.set_content(R"({"error":"Missing model name"})", "application/json");
            return;
        }

        if (!findModel(getModels(), modelName)) {
            res.status = 400;
            res.set_content(R"({"error":"Model is not in the recommended list"})", "application/json");
            return;
        }

        string error;
        const bool installedBefore = isOllamaInstalled();
        if (!pullModel(modelName, &error)) {
            res.status = 500;
            json result = {{"error", error}, {"model", modelName}};
            res.set_content(result.dump(), "application/json");
            return;
        }

        json result = {
            {"success", true},
            {"model", modelName},
            {"ollamaInstalledDuringRequest", !installedBefore},
            {"running", isOllamaRunning()}
        };
        res.set_content(result.dump(), "application/json");
    });

    server.set_pre_routing_handler([](const httplib::Request&, httplib::Response& res) {
        res.set_header("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
        res.set_header("Pragma", "no-cache");
        return httplib::Server::HandlerResponse::Unhandled;
    });

    if (!server.set_mount_point("/", "./frontend")) {
        cerr << "Frontend folder not found.\n";
        return 1;
    }

    // Connect window from DesktopWindow 
    thread([] {
        for (int i = 0; i < 50; ++i) {
            httplib::Client client("127.0.0.1", 8080);
            client.set_connection_timeout(0, 200000);
            if (auto res = client.Get("/api/health"); res && res->status == 200) {
                break;
            }
            this_thread::sleep_for(chrono::milliseconds(100));
        }

        if (openDesktopAppWindow(L"http://127.0.0.1:8080/")) {
            cout << "Desktop UI window launched.\n";
        } else {
            cerr << "Failed to open desktop UI window. "
                    "Open http://127.0.0.1:8080/ manually.\n";
        }
    }).detach();

    // keep the HTTP connection alive
    server.set_read_timeout(600, 0);
    server.set_write_timeout(600, 0);
    server.set_idle_interval(0, 200000);

    cout << "Server running at http://127.0.0.1:8080\n";
    if (!server.listen("127.0.0.1", 8080)) {
        cerr << "Failed to start server.\n";
        return 1;
    }
    return 0;
}