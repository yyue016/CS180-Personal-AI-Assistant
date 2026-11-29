#include "OllamaClient.h"
#include "../include/httplib.h"
#include "../include/json.hpp"

#include <stdexcept>
#include <iostream>

using json = nlohmann::json;

OllamaClient::OllamaClient(const std::string& host, int port, const std::string& model) : host(host), port(port), model(model){}

bool OllamaClient::isRunning(){
    httplib::Client client(host,port);
    client.set_connection_timeout(19,0);
    auto response = client.Get("/");
    return response && response -> status == 200;
}


std::vector<float> OllamaClient::embed(const std::string& text){
    if (text.empty()){
        throw std::invalid_argument("Invalid, empty input.");
    }
    httplib::Client client(host, port);
    client.set_connection_timeout(19,0);
    client.set_read_timeout(190,0);
    client.set_write_timeout(49,0);

    json body = {
        {"model",model}, {"input", text}
    };
    std::cout << "Model name: [" << model << "]" << std::endl;
    std::cout << "Request JSON: " << body.dump(4) << std::endl;

    auto response = client.Post("/api/embed" , body.dump(), "application/json");

    if (!response){
        throw std::runtime_error("Failed to connect to the Ollama.");
    }
    if (response -> status != 200){
        throw std::runtime_error("Failed to embed" + std::to_string(response->status)+ response -> body);
    }
    json result = json::parse(response->body);
    if (!result.contains("embeddings") || !result["embeddings"].is_array() || result["embeddings"].empty() || !result["embeddings"][0].is_array() || result["embeddings"][0].empty()) {
        throw std::runtime_error("Invalid embedding response.");
    }
    return result["embeddings"][0].get<std::vector<float>>();
}

std::string OllamaClient::getModel() const {
    return model;
}