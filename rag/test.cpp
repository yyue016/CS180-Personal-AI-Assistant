#include "RagTypes.h"
#include "OllamaClient.h"
#include "RagIngest.h"
#include "RagStore.h"
#include "RagRetrieve.h"
#include "RagContext.h"

#include <iostream>
#include <cassert>
#include <stdexcept>

int main() {

    try {

        OllamaClient client;

        if (!client.isRunning()) {
            std::cerr << "Ollama is not running.\n";
            return 1;
        }

        RagIngest ingest(client, 500, 100);

        RagStore store(
            "data/test_index",
            "nomic-embed-text",
            768
        );

        RagRetrieve retrieve(client, store);

        RagContext context(6019);

        store.clear();

        std::string chatModel;

        std::cout << "Enter chat model: ";
        std::getline(std::cin, chatModel);


        // Document 1: Project progress

        Document doc1{};

        doc1.meta.id = "doc1";
        doc1.meta.name = "progress.txt";
        doc1.meta.category = "Project";

        doc1.text =
            "The user has completed the RAG retrieval "
            "and context construction modules. "
            "The next unfinished development task is "
            "LLM integration for the Personal AI Assistant. "
            "Frontend integration has not started.";


        // Document 2: Schedule

        Document doc2{};

        doc2.meta.id = "doc2";
        doc2.meta.name = "schedule.txt";
        doc2.meta.category = "Schedule";

        doc2.text =
            "The CS180 project is due on Wednesday. "
            "The user needs to complete backend development "
            "and test the system before the project demo.";


        // Document 3: Personal preferences

        Document doc3{};

        doc3.meta.id = "doc3";
        doc3.meta.name = "preferences.txt";
        doc3.meta.category = "Preference";

        doc3.text =
            "The user prefers completing backend development "
            "before working on frontend development. "
            "The user prefers testing individual modules "
            "before integrating the entire system.";


        // Phase 1: Ingest and store

        store.saveChunks(ingest.ingest(doc1));
        store.saveChunks(ingest.ingest(doc2));
        store.saveChunks(ingest.ingest(doc3));

        indexMeta meta = store.loadMeta();

        assert(meta.documentcount == 3);
        assert(meta.dimension == 768);

        std::cout << "\n===== PAA Database =====\n";

        std::cout << "Documents: "
                  << meta.documentcount << std::endl;

        std::cout << "Chunks: "
                  << meta.chunkcount << std::endl;

        std::cout << "Embedding model: "
                  << meta.embeddingModel << std::endl;

        std::cout << "Chat model: "
                  << chatModel << std::endl;


        // Phase 2: Interactive PAA

        std::string question;

        while (true) {

            std::cout << "\nEnter question (exit to stop): ";

            if (!std::getline(std::cin, question)) {
                break;
            }

            if (question == "exit") {
                break;
            }

            if (question.find_first_not_of(" \t\r\n")
                == std::string::npos) {
                continue;
            }


            // Step 1: Retrieval

            std::vector<searchresult> results =
                retrieve.retrieve(question, 3, 0.35f);

            std::cout << "\n===== Retrieved Sources =====\n";

            for (const auto& result : results) {

                std::cout << "Source: "
                          << result.source << std::endl;

                std::cout << "Score: "
                          << result.score << std::endl;
            }


            // Step 2: Context construction

            std::string prompt =
                context.buildPrompt(question, results);


            // Step 3: LLM generation

            std::cout << "\nGenerating PAA response...\n";

            std::string answer =
                client.chat(chatModel, prompt);


            // Step 4: Display answer

            std::cout << "\n===== PAA Response =====\n\n";

            std::cout << answer << std::endl;
        }

    }
    catch (const std::exception& e) {

        std::cerr << "Error: "
                  << e.what() << std::endl;

        return 1;
    }

    return 0;
}