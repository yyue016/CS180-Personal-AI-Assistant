#include "include/httplib.h"
#include "include/json.hpp"
#include "ModelRecommendation.h"
#include "Modeldownload.h"
#include "DesktopWindow.h"
#include "rag/OllamaClient.h"
#include "rag/RagStore.h"
#include "rag/RagIngest.h"
#include "rag/RagRetrieve.h"
#include "rag/RagContext.h"
#include "rag/ProfileStore.h"
#include "rag/RagTypes.h"
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <thread>

using namespace std;
using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

UserProfile profileFromJson(const json& body) {
    UserProfile profile;
    profile.displayName = body.value("displayName", "");
    profile.language = body.value("language", "");
    profile.responseTone = body.value("responseTone", "");
    profile.answerLength = body.value("answerLength", "");
    profile.examplePreferences = body.value("examplePreferences", "");
    return profile;
}

json profileToJson(const UserProfile& profile) {
    return {
        {"displayName", profile.displayName},
        {"language", profile.language},
        {"responseTone", profile.responseTone},
        {"answerLength", profile.answerLength},
        {"examplePreferences", profile.examplePreferences}
    };
}

string makeDocId() {
    const auto ms = chrono::duration_cast<chrono::milliseconds>(chrono::system_clock::now().time_since_epoch()).count();
    return "doc_" + to_string(ms);
}

string toLowerExt(string name) {
    for (char& c : name) {
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    }
    const auto pos = name.find_last_of('.');
    if (pos == string::npos) {
        return "";
    }
    return name.substr(pos);
}

bool isSupportedTextFile(const string& filename) {
    const string ext = toLowerExt(filename);
    return ext == ".txt" || ext == ".md" || ext == ".csv" || ext == ".log";
}

bool ensureEmbedReady(string* errorOut) {
    if (!ensureOllamaReady(errorOut)) {
        return false;
    }
    return pullModel("nomic-embed-text", errorOut);
}

} 

int main() {
    httplib::Server server;
    OllamaClient ollamaClient;
    RagStore ragStore;
    ProfileStore profileStore;
    RagContext ragContext;

    server.Get("/api/health", [](const httplib::Request&, httplib::Response& res) {
        json result = {{"status", "success"}, {"message", "Backend is running"}};
        res.set_content(result.dump(), "application/json");
    });

    server.Get("/api/hardware", [](const httplib::Request&, httplib::Response& res) {
        HardwareInfo hardware = detectHardware();
        json result = {{"totalRAM", hardware.totalRAM}, {"availableRAM", hardware.availableRAM}};
        res.set_content(result.dump(), "application/json");
    });

    server.Get("/api/models", [](const httplib::Request&, httplib::Response& res) {
        HardwareInfo hardware = detectHardware();
        auto models = getModels();
        json result = json::array();
        for (const auto& model : models) {
            auto compatibility = checkCompatibility(hardware, model);
            result.push_back({
                {"name", model.name},
                {"responseTime", model.responseTime},
                {"peakRAM", model.peakRAM},
                {"peakVRAM", model.peakVRAM},
                {"suggestedRAM", model.suggestedRAM},
                {"compatibility", compatibilityLabel(compatibility)}
            });
        }
        res.set_content(result.dump(), "application/json");
    });

    server.Get("/api/ollama/status", [](const httplib::Request&, httplib::Response& res) {
        json result = {{"installed", isOllamaInstalled()}, {"running", isOllamaRunning()}};
        res.set_content(result.dump(), "application/json");
    });

    server.Post("/api/ollama/install", [](const httplib::Request&, httplib::Response& res) {
        if (!installOllama()) {
            res.status = 500;
            res.set_content(R"({"error":"Ollama installation failed"})", "application/json");
            return;
        }
        bool running = startOllama();
        json result = {{"installed", true}, {"running", running}};
        res.set_content(result.dump(), "application/json");
    });

    server.Post("/api/ollama/start", [](const httplib::Request&, httplib::Response& res) {
        bool running = startOllama();
        if (!running) {
            res.status = 503;
        }
        json result = {{"running", running}};
        res.set_content(result.dump(), "application/json");
    });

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

    server.Get("/api/profile", [&profileStore](const httplib::Request&, httplib::Response& res) {
        try {
            res.set_content(profileToJson(profileStore.load()).dump(), "application/json");
        } catch (const exception& ex) {
            res.status = 500;
            json result = {{"error", ex.what()}};
            res.set_content(result.dump(), "application/json");
        }
    });

    server.Post("/api/profile", [&profileStore](const httplib::Request& req, httplib::Response& res) {
        try {
            const json body = json::parse(req.body.empty() ? "{}" : req.body);
            UserProfile profile = profileFromJson(body);
            profileStore.save(profile);
            res.set_content(profileToJson(profile).dump(), "application/json");
        } catch (const exception& ex) {
            res.status = 400;
            json result = {{"error", ex.what()}};
            res.set_content(result.dump(), "application/json");
        }
    });

    server.Get("/api/docs", [&ragStore](const httplib::Request&, httplib::Response& res) {
        try {
            auto chunks = ragStore.loadChunks();
            json docs = json::object();
            for (const auto& chunk : chunks) {
                if (!docs.contains(chunk.docid)) {
                    docs[chunk.docid] = {
                        {"id", chunk.docid},
                        {"name", chunk.sourcename},
                        {"chunkCount", 0}
                    };
                }
                docs[chunk.docid]["chunkCount"] =
                    docs[chunk.docid]["chunkCount"].get<int>() + 1;
            }
            json result = json::array();
            for (auto it = docs.begin(); it != docs.end(); ++it) {
                result.push_back(it.value());
            }
            res.set_content(result.dump(), "application/json");
        } catch (const exception& ex) {
            res.status = 500;
            json result = {{"error", ex.what()}};
            res.set_content(result.dump(), "application/json");
        }
    });

    server.Post("/api/docs/upload", [&](const httplib::Request& req, httplib::Response& res) {
        try {
            string filename;
            string text;

            if (req.is_multipart_form_data()) {
                if (!req.form.has_file("file")) {
                    res.status = 400;
                    res.set_content(R"({"error":"Missing file field"})", "application/json");
                    return;
                }
                const auto file = req.form.get_file("file");
                filename = file.filename;
                text = file.content;
            } else {
                const json body = json::parse(req.body.empty() ? "{}" : req.body);
                filename = body.value("name", "notes.txt");
                text = body.value("text", "");
            }

            if (filename.empty()) {
                filename = "upload.txt";
            }
            if (!isSupportedTextFile(filename)) {
                res.status = 400;
                res.set_content(
                    R"({"error":"Only .txt/.md/.csv/.log are supported for RAG upload right now"})",
                    "application/json");
                return;
            }
            if (text.find_first_not_of(" \t\r\n") == string::npos) {
                res.status = 400;
                res.set_content(R"({"error":"Uploaded file is empty"})", "application/json");
                return;
            }

            string error;
            if (!ensureEmbedReady(&error)) {
                res.status = 503;
                json result = {{"error", error}};
                res.set_content(result.dump(), "application/json");
                return;
            }

            Document doc;
            doc.meta.id = makeDocId();
            doc.meta.name = filename;
            doc.meta.category = "uploaded";
            doc.meta.entertime = to_string(
                chrono::duration_cast<chrono::seconds>(
                    chrono::system_clock::now().time_since_epoch())
                    .count());
            doc.text = text;

            fs::create_directories("data/docs");
            const fs::path rawPath = fs::path("data/docs") / (doc.meta.id + "_" + filename);
            {
                ofstream raw(rawPath, ios::binary);
                raw << text;
            }

            RagIngest ingest(ollamaClient);
            auto chunks = ingest.ingest(doc);
            ragStore.saveChunks(chunks);

            json result = {
                {"success", true},
                {"docId", doc.meta.id},
                {"name", doc.meta.name},
                {"chunkCount", chunks.size()}
            };
            res.set_content(result.dump(), "application/json");
        } catch (const exception& ex) {
            res.status = 500;
            json result = {{"error", ex.what()}};
            res.set_content(result.dump(), "application/json");
        }
    });

    server.Post("/api/rag/query", [&](const httplib::Request& req, httplib::Response& res) {
        try {
            const json body = json::parse(req.body.empty() ? "{}" : req.body);
            const string question = body.value("question", "");
            const int topK = body.value("top_k", 3);
            const float minScore = body.value("min_score", 0.35f);

            string error;
            if (!ensureEmbedReady(&error)) {
                res.status = 503;
                json result = {{"error", error}};
                res.set_content(result.dump(), "application/json");
                return;
            }

            RagRetrieve retrieve(ollamaClient, ragStore);
            auto hits = retrieve.retrieve(question, topK, minScore);
            json resultHits = json::array();
            for (const auto& hit : hits) {
                resultHits.push_back({
                    {"source", hit.source},
                    {"snippet", hit.snippet},
                    {"score", hit.score},
                    {"docId", hit.docid},
                    {"chunkId", hit.chunkid}
                });
            }
            json result = {
                {"hits", resultHits},
                {"model", ollamaClient.getModel()}
            };
            res.set_content(result.dump(), "application/json");
        } catch (const exception& ex) {
            res.status = 500;
            json result = {{"error", ex.what()}};
            res.set_content(result.dump(), "application/json");
        }
    });

    server.Post("/api/chat", [&](const httplib::Request& req, httplib::Response& res) {
        try {
            const json body = json::parse(req.body.empty() ? "{}" : req.body);
            const string message = body.value("message", "");
            string modelName = body.value("model", "");
            if (modelName.empty()) {
                modelName = body.value("aiModel", "");
            }

            if (message.find_first_not_of(" \t\r\n") == string::npos) {
                res.status = 400;
                res.set_content(R"({"error":"Empty message"})", "application/json");
                return;
            }
            if (modelName.empty()) {
                res.status = 400;
                res.set_content(
                    R"({"error":"No model selected. Choose and download a model in Settings."})",
                    "application/json");
                return;
            }

            UserProfile profile = profileStore.load();
            if (body.contains("profile") && body["profile"].is_object()) {
                profile = profileFromJson(body["profile"]);
            } else {
                // Allow flat fields from the frontend localStorage payload.
                if (body.contains("displayName")) {
                    profile = profileFromJson(body);
                }
            }

            string error;
            if (!ensureEmbedReady(&error)) {
                res.status = 503;
                json result = {{"error", error}};
                res.set_content(result.dump(), "application/json");
                return;
            }

            vector<searchresult> hits;
            try {
                RagRetrieve retrieve(ollamaClient, ragStore);
                hits = retrieve.retrieve(message, 3, 0.35f);
            } catch (const exception& ex) {
                // Empty / incompatible index should not block chat.
                cerr << "[RAG] retrieve skipped: " << ex.what() << endl;
                hits.clear();
            }

            const string prompt = ragContext.buildPrompt(message, hits, profile);
            const string answer = ollamaClient.chat(modelName, prompt);

            json sources = json::array();
            for (const auto& hit : hits) {
                sources.push_back({
                    {"source", hit.source},
                    {"snippet", hit.snippet},
                    {"score", hit.score}
                });
            }

            json result = {
                {"reply", answer},
                {"model", modelName},
                {"sources", sources}
            };
            res.set_content(result.dump(), "application/json");
        } catch (const exception& ex) {
            res.status = 500;
            json result = {{"error", ex.what()}};
            res.set_content(result.dump(), "application/json");
        }
    });

    server.set_logger([](const httplib::Request& req, const httplib::Response& res) {
        cout << "[Backend] " << req.method << " " << req.path << " -> " << res.status << endl;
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
