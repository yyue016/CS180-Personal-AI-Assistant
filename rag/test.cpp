#include "RagTypes.h"
#include "OllamaClient.h"
#include "RagIngest.h"
#include "RagStore.h"
#include "RagRetrieve.h"

#include <iostream>
#include <cassert>
#include <iomanip>

int main() {

    try {

        OllamaClient client;

        RagIngest ingest(client, 500, 100);

        RagStore store(
            "data/test_index",
            "nomic-embed-text",
            768
        );

        RagRetrieve retrieve(client, store);

        store.clear();


        // Document 1: RAG

        Document doc1{};

        doc1.meta.id = "doc1";
        doc1.meta.name = "rag.txt";

        doc1.text =
            "Retrieval augmented generation is a technique "
            "that retrieves relevant information from external "
            "documents. The retrieved information provides "
            "additional context to large language models. "
            "Embedding models convert documents and user "
            "questions into numerical vectors.";


        // Document 2: C++

        Document doc2{};

        doc2.meta.id = "doc2";
        doc2.meta.name = "cpp.txt";

        doc2.text =
            "C++ supports multithreading through std::thread, "
            "mutexes, atomic variables and condition variables. "
            "A mutex prevents multiple threads from accessing "
            "a critical section simultaneously. Condition "
            "variables allow threads to wait for notifications.";


        // Document 3: Food

        Document doc3{};

        doc3.meta.id = "doc3";
        doc3.meta.name = "food.txt";

        doc3.text =
            "Pizza is an Italian dish made with dough, "
            "tomato sauce and mozzarella cheese. "
            "The pizza is usually baked in an oven. "
            "Common toppings include mushrooms, "
            "pepperoni and vegetables.";


        // Ingest and save documents

        store.saveChunks(ingest.ingest(doc1));
        store.saveChunks(ingest.ingest(doc2));
        store.saveChunks(ingest.ingest(doc3));


        // Display database metadata

        indexMeta meta = store.loadMeta();

        std::cout << "\n===== RAG Database =====\n";

        std::cout << "Model: "
                  << meta.embeddingModel << "\n";

        std::cout << "Dimension: "
                  << meta.dimension << "\n";

        std::cout << "Documents: "
                  << meta.documentcount << "\n";

        std::cout << "Chunks: "
                  << meta.chunkcount << "\n";


        // Test 1: Relevant question

        auto results = retrieve.retrieve(
            "What is retrieval augmented generation?",
            1,
            0.35f
        );

        assert(!results.empty());
        assert(results.size() == 1);
        assert(results[0].docid == "doc1");

        std::cout << "\nRelevant question: PASS\n";


        // Test 2: Top K

        results = retrieve.retrieve(
            "How do threads work in C++?",
            2,
            -1.0f
        );

        assert(results.size() == 2);
        assert(results[0].score >= results[1].score);

        std::cout << "Top K and sorting: PASS\n";


        // Test 3: Threshold filtering

        results = retrieve.retrieve(
            "What is RAG?",
            3,
            0.5f
        );

        for (const auto& result : results) {
            assert(result.score >= 0.5f);
        }

        std::cout << "Threshold filtering: PASS\n";


        // Interactive retrieval

        std::string question;

        while (true) {

            std::cout
                << "\nEnter question (exit to stop): ";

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

            auto results = retrieve.retrieve(
                question,
                3,
                0.35f
            );

            if (results.empty()) {

                std::cout
                    << "No relevant results.\n";

                continue;
            }

            for (const auto& result : results) {

                std::cout
                    << "\n------------------------\n";

                std::cout
                    << "Chunk ID: "
                    << result.chunkid << "\n";

                std::cout
                    << "Document ID: "
                    << result.docid << "\n";

                std::cout
                    << "Source: "
                    << result.source << "\n";

                std::cout
                    << "Score: "
                    << std::fixed
                    << std::setprecision(4)
                    << result.score << "\n";

                std::cout
                    << "Text: "
                    << result.snippet << "\n";
            }
        }

    }
    catch (const std::exception& e) {

        std::cerr << "Error: "
                  << e.what() << "\n";

        return 1;
    }

    return 0;
}