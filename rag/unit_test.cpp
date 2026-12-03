#include "rag_Unit_tests.h"
#include "RagIngest.h"
#include "RagRetrieve.h"
#include "RagContext.h"
#include "ProfileStore.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <tuple>

#include <deque>
#include <iostream>
#include <utility>
#include <stdexcept>

namespace {
// Each expected call contains its input text and the vector the stub returns.
std::deque<std::pair<std::string, std::vector<float>>> expectedEmbeddingCalls;
}
OllamaClient::OllamaClient(const std::string& host, int port, const std::string& model)
    : host(host), port(port), model(model) {}

std::vector<float> OllamaClient::embed(const std::string& text) {
    // The stub checks that the expected embedding request is made in the correct order.
    if (expectedEmbeddingCalls.empty() || expectedEmbeddingCalls.front().first != text) {
        throw std::logic_error("Unexpected embedding request");
    }
    // Move the vector out of the deque to avoid copying large embeddings.
    auto embedding = std::move(expectedEmbeddingCalls.front().second);
    expectedEmbeddingCalls.pop_front();
    return embedding;
}

void test_ChunkSplitting(
    RagIngest& ingest,
    const std::string& input,
    std::size_t stride,
    const std::vector<std::size_t>& expectedChunkSizes
) {
    const auto chunks = ingest.chunkText(input);
    const std::string label = std::to_string(input.size()) + " input bytes";

    if (chunks.size() != expectedChunkSizes.size()) {
        throw std::runtime_error(label + ": wrong number of chunks");
    }

    for (std::size_t i = 0; i < chunks.size(); ++i) {
        const std::string chunkLabel = label + ", chunk " + std::to_string(i + 1);

        // substr() can return fewer bytes at the end, so check length separately.
        if (chunks[i].size() != expectedChunkSizes[i]) {
            throw std::runtime_error(chunkLabel + ": wrong size");
        }

        const auto expected = input.substr(i * stride, expectedChunkSizes[i]);
        if (chunks[i] != expected) {
            throw std::runtime_error(chunkLabel + ": wrong content");
        }
    }

    std::cout << "PASS " << label << '\n';
}

void test_Ingest_InputValidation(
    RagIngest& ingest,
    Document doc,
    const std::string& expectedError
) {

    try {
        ingest.ingest(doc);
    } catch (const std::invalid_argument& error) {
        // Verify that the intended validation rule rejected the input.
        if (expectedError != error.what()) {
            throw std::runtime_error(
                "Expected \"" + expectedError + "\", got \"" + error.what() + "\"");
        }

        std::cout << "PASS " << expectedError << '\n';
        return;
    }

    throw std::runtime_error("Expected std::invalid_argument: " + expectedError);
}

void test_Ingest_ValidDocument(
    RagIngest& ingest,
    Document doc,
    const std::vector<std::string>& expectedTexts,
    const std::vector<std::vector<float>>& expectedEmbeddings
) {
    if (expectedTexts.size() != expectedEmbeddings.size()) {
        throw std::logic_error("Each expected chunk must have an embedding");
    }

    const auto chunks = ingest.ingest(doc);

    if (chunks.size() != expectedTexts.size() || doc.meta.chunkCount != expectedTexts.size()) {
        throw std::runtime_error("Valid document: wrong chunk count");
    }
    if (!expectedEmbeddingCalls.empty()) {
        throw std::runtime_error("Valid document: an embedding request was skipped");
    }

    for (std::size_t i = 0; i < chunks.size(); ++i) {
        const auto& chunk = chunks[i];
        if (chunk.id != doc.meta.id + "_chunk_" + std::to_string(i) ||
            chunk.docid != doc.meta.id || chunk.sourcename != doc.meta.name ||
            chunk.category != doc.meta.category || chunk.chunkindex != i) {
            throw std::runtime_error("Valid document: wrong metadata for chunk " + std::to_string(i));
        }
        if (chunk.text != expectedTexts[i] || chunk.embedding != expectedEmbeddings[i]) {
            throw std::runtime_error("Valid document: wrong text or embedding for chunk " + std::to_string(i));
        }
    }

    std::cout << "PASS valid document ingestion\n";
}

std::string OllamaClient::getModel() const {
    return model;
}

void test_CosineSimilarity(
    const std::vector<float>& left,
    const std::vector<float>& right,
    float expectedScore,
    float tolerance
) {
    // Run the real calculation and allow small floating-point differences.
    const float score = RagRetrieve::cosineSimilarity(left, right);
    if (!(std::abs(score - expectedScore) <= tolerance)) {
        throw std::runtime_error("Cosine similarity: expected " +
            std::to_string(expectedScore) + ", got " + std::to_string(score));
    }
    std::cout << "PASS cosine similarity " << expectedScore << '\n';
}

void test_Retrieval(
    RagRetrieve& retriever,
    const std::string& question,
    int topK,
    float minScore,
    const std::vector<searchresult>& expectedResults,
    float scoreTolerance
) {
    // Use the index and query embedding prepared by main().
    const auto results = retriever.retrieve(question, topK, minScore);
    if (!expectedEmbeddingCalls.empty() || results.size() != expectedResults.size()) {
        throw std::runtime_error("Retrieval: wrong result count or skipped embedding request");
    }

    for (std::size_t i = 0; i < results.size(); ++i) {
        // Compare results at the same index to verify rank as well as content.
        const auto& actual = results[i];
        const auto& expected = expectedResults[i];
        if (std::tie(actual.chunkid, actual.docid, actual.source, actual.category, actual.snippet) !=
            std::tie(expected.chunkid, expected.docid, expected.source, expected.category, expected.snippet) ||
            !(std::abs(actual.score - expected.score) <= scoreTolerance)) {
            throw std::runtime_error("Retrieval: wrong result at index " + std::to_string(i));
        }
    }
    std::cout << "PASS retrieval with topK=" << topK << ", minScore=" << minScore << '\n';
}

void test_ContextConstruction(
    const RagContext& context,
    const std::vector<searchresult>& results,
    const std::string& expectedContext
) {
    // Exact comparison checks the labels, formatting, and retained sources.
    if (context.buildContext(results) != expectedContext) {
        throw std::runtime_error("Context construction: unexpected context text");
    }
    std::cout << "PASS context construction\n";
}

void test_PromptConstruction(
    const RagContext& context,
    const std::string& question,
    const std::vector<searchresult>& results,
    const UserProfile& profile,
    const std::vector<std::string>& expectedFragments,
    const std::vector<std::string>& unexpectedFragments
) {
    const auto prompt = context.buildPrompt(question, results, profile);

    // Assert the meaningful parts without fixing every word of the prompt.
    for (const auto& fragment : expectedFragments) {
        if (prompt.find(fragment) == std::string::npos) {
            throw std::runtime_error("Prompt: missing fragment: " + fragment);
        }
    }
    for (const auto& fragment : unexpectedFragments) {
        if (prompt.find(fragment) != std::string::npos) {
            throw std::runtime_error("Prompt: unexpected fragment: " + fragment);
        }
    }
    std::cout << "PASS prompt construction\n";
}

namespace {
void checkStoredChunks(const std::vector<Chunk>& actual,
                       const std::vector<Chunk>& expected
) {
    if (actual.size() != expected.size()) {
        throw std::runtime_error("Index: wrong number of stored chunks");
    }
    for (std::size_t i = 0; i < actual.size(); ++i) {
        const auto& a = actual[i];
        const auto& b = expected[i];
        // Compare all fields stored in the index.
        if (std::tie(a.id, a.docid, a.sourcename, a.category, a.chunkindex, a.text, a.embedding) !=
            std::tie(b.id, b.docid, b.sourcename, b.category, b.chunkindex, b.text, b.embedding)) {
            throw std::runtime_error("Index: wrong fields at chunk index " + std::to_string(i));
        }
    }
}
}

void test_IndexSaveLoad(RagStore& writer, 
                         const RagStore& reader,
                         const std::vector<Chunk>& chunks
) {
    // Write through one instance and read through another 
    // we check if they share the same index.
    writer.saveChunks(chunks);
    checkStoredChunks(reader.loadChunks(), chunks);
    std::cout << "PASS index round trip\n";
}

void test_DocumentDeletion(RagStore& store, 
                           const std::string& docId,
                           bool expectedDeleted,
                           const std::vector<Chunk>& expectedRemainingChunks
) {
    // Check both the return value and the index contents after deletion.
    if (store.deleteDocument(docId) != expectedDeleted) {
        throw std::runtime_error("Document deletion: unexpected return value for " + docId);
    }
    checkStoredChunks(store.loadChunks(), expectedRemainingChunks);
    std::cout << "PASS deletion check for " << docId << '\n';
}

void test_ProfileSaveLoad(const ProfileStore& writer, 
                           const ProfileStore& reader,
                           const UserProfile& profile
) {
    writer.save(profile);
    const auto loaded = reader.load();

    // Check every field written to the profile file.
    // Compare the loaded profile with the original profile using std::tie to create tuples of the fields for comparison.
    // if any field differs, throw a runtime error indicating that the profile fields changed.
    if (std::tie(loaded.displayName, loaded.language, loaded.responseTone,
                 loaded.answerLength, loaded.examplePreferences) !=
        std::tie(profile.displayName, profile.language, profile.responseTone,
                 profile.answerLength, profile.examplePreferences)) {
        throw std::runtime_error("Profile round trip: profile fields changed");
    }
    // all fields match
    std::cout << "PASS profile round trip\n";
}

int main() {
    try {

        // Use a stubbed OllamaClient to avoid depending on an actual server or model
        // preset for chunksizes and overlap sizes
        OllamaClient client;
        constexpr std::size_t chunkSize = 800;
        constexpr std::size_t overlap = 100;
        constexpr std::size_t stride = chunkSize - overlap;
        RagIngest ingest(client, chunkSize, overlap);

        // Prepare a patterned input so incorrect starting offsets are visible.
        std::string sampleText;
        for (std::size_t i = 0; i < 1501; ++i) {
            sampleText.push_back(static_cast<char>('A' + i % 23));
        }

        // Each call supplies the input text and its expected chunk sizes.
        test_ChunkSplitting(ingest, "", stride, {});
        test_ChunkSplitting(ingest, sampleText.substr(0, 1), stride, {1});
        test_ChunkSplitting(ingest, sampleText.substr(0, 799), stride, {799});
        test_ChunkSplitting(ingest, sampleText.substr(0, 800), stride, {800});
        test_ChunkSplitting(ingest, sampleText.substr(0, 801), stride, {800, 101});
        test_ChunkSplitting(ingest, sampleText.substr(0, 1000), stride, {800, 300});
        test_ChunkSplitting(ingest, sampleText.substr(0, 1499), stride, {800, 799});
        test_ChunkSplitting(ingest, sampleText.substr(0, 1500), stride, {800, 800});
        test_ChunkSplitting(ingest, sampleText, stride, {800, 800, 101});

        // Test input validation for documents with missing or invalid fields.
        Document missingId{};
        missingId.text = "Valid document text.";
        test_Ingest_InputValidation(ingest, missingId, "Empty Document id.");

        Document emptyText{};
        emptyText.meta.id = "empty-text";
        test_Ingest_InputValidation(ingest, emptyText, "Empty Document text.");

        Document oversized{};
        oversized.meta.id = "oversized";
        oversized.text.assign(512 * 1024 + 1, 'A');
        test_Ingest_InputValidation(ingest, oversized, "Document exceeds size limitation.");

        // Testing whether we can access the correct char at desinated position
        // The second chunk contains the last 100 A bytes and the new B byte.
        Document valid{};
        valid.meta.id = "notes";
        valid.meta.name = "notes.txt";
        valid.meta.category = "course";
        valid.text = std::string(800, 'A') + "B";
        const std::vector<std::string> expectedTexts{
            std::string(800, 'A'), std::string(100, 'A') + "B"
        };
        // initialize the expected embeddings for the two chunks
        const std::vector<std::vector<float>> expectedEmbeddings{
            {1.0f, 0.0f}, {0.0f, 1.0f}
        };

        // Set up the stub here so the test function only runs checks. These are our expected embedding calls for the two chunks of the valid document.
        expectedEmbeddingCalls = {
            {"search_document: " + expectedTexts[0], expectedEmbeddings[0]},
            {"search_document: " + expectedTexts[1], expectedEmbeddings[1]}
        };
        // we test it
        test_Ingest_ValidDocument(ingest, valid, expectedTexts, expectedEmbeddings);


        //testing for cosine similarity
        constexpr float scoreTolerance = 0.0001f;
        test_CosineSimilarity({1, 0}, {1, 0}, 1.0f, scoreTolerance);
        test_CosineSimilarity({1, 0}, {0, 1}, 0.0f, scoreTolerance);
        test_CosineSimilarity({1, 0}, {-1, 0}, -1.0f, scoreTolerance);
        test_CosineSimilarity({1, 0}, {1, 1}, 0.7071068f, scoreTolerance);

        // Use an isolated index and profile instead of the application's data.
        namespace fs = std::filesystem;
        const auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto testDir = fs::temp_directory_path() / ("cs180-rag-tests-" + std::to_string(timestamp));
        if (!fs::create_directory(testDir)) {
            throw std::runtime_error("Could not create a fresh test directory");
        }
        const auto indexPath = (testDir / "index").string();
        RagStore writer(indexPath, client.getModel(), 2);
        RagStore reader(indexPath, client.getModel(), 2);

        const Chunk low{"low", "other", "other.txt", "notes", 0, "A different topic.", {-1, 0}};
        const Chunk edge{"edge", "course", "course.txt", "notes", 0, "Related evidence.", {0, 1}};
        const Chunk high{"high", "course", "course.txt", "notes", 1, "Direct evidence.", {1, 0}};


        // Seed a separate index so retrieval does not depend on the round-trip test.
        // we create a index to store the location for the chunks and save the chunks to the index
        const auto retrievalPath = (testDir / "retrieval").string();
        RagStore retrievalStore(retrievalPath, client.getModel(), 2);   // we create a new RagStore object for retrieval
        retrievalStore.saveChunks({low, edge, high}); // manuallt store in the chucnks with low, edge, high score respectively
        RagRetrieve retriever(client, retrievalStore);
        // define the question and answer 
        const std::string question = "What is the evidence?";
        const searchresult highHit{"high", "course", "course.txt", "notes", "Direct evidence.", 1.0f};
        const searchresult edgeHit{"edge", "course", "course.txt", "notes", "Related evidence.", 0.0f};
        // don't need low because it will be filtered out --> minimum score is 0.0f

        //run it with expected calls
        expectedEmbeddingCalls = {{"search_query: " + question, {1, 0}}};
        test_Retrieval(retriever, question, 3, 0.0f, {highHit, edgeHit}, scoreTolerance);
        expectedEmbeddingCalls = {{"search_query: " + question, {1, 0}}};
        test_Retrieval(retriever, question, 1, 0.0f, {highHit}, scoreTolerance);


        // Test on RagContext and prompt construction
        // manually create the expected context blocks for the two hits --> formatted already
        const std::string firstBlock =
            "[Source 1]\nFile: course.txt\nChunk ID: high\n"
            "Score: 1.0000\nContent: Direct evidence.\n";
        const std::string secondBlock =
            "[Source 2]\nFile: course.txt\nChunk ID: edge\n"
            "Score: 0.0000\nContent: Related evidence.\n";
        // create 2 object with default and shorter maxlength 
        const RagContext contextDefault;
        const RagContext oneSourceOnly(firstBlock.size());
        // test the context construction with the two different RagContext objects
        test_ContextConstruction(contextDefault, {highHit, edgeHit}, firstBlock + secondBlock);
        test_ContextConstruction(oneSourceOnly, {highHit, edgeHit}, firstBlock);

        // create the user's profile for the prompt construction test
        const UserProfile profile{"Oliver", "Chinese", "friendly", "short", "C++"};

        // run the test for those 2 objects
        test_PromptConstruction(
            contextDefault, question, {highHit}, profile,
            {firstBlock, question, "Language: Chinese", "Answer Length: short"},
            {"No relevant local documents were retrieved"});
        test_PromptConstruction(
            oneSourceOnly, question, {}, profile,
            {question, "No relevant local documents were retrieved"},
            {"[Source 1]"});

        // Test on ProfileStore
        // path creation for the profile store and initialize the ProfileStore objects for writing and reading
        const auto profilePath = (testDir / "profile.json").string();
        const ProfileStore profileWriter(profilePath);
        const ProfileStore profileReader(profilePath);

        // run the test for the profile write in , then read out and compare the fields
        test_ProfileSaveLoad(profileWriter, profileReader, profile);
        test_IndexSaveLoad(writer, reader, {low, edge, high});


        // Test on RagStore document deletion
        const auto deletionPath = (testDir / "deletion").string();
        // initialize the object 
        RagStore deletionStore(deletionPath, client.getModel(), 2);
        deletionStore.saveChunks({low, edge, high});

        // run the test for the document deletion with the expected result and remaining chunks
        test_DocumentDeletion(deletionStore, "course", true, {low}); // low because it is the only one left after deleting the document with id "course"
        test_DocumentDeletion(deletionStore, "missing", false, {low}); 
        //// we reuse the same deletionStore object to test the deletion of a non-existing document,
        // it should return false and the remaining chunks should still be {low}

        // remove the temporary files and directories created for testing.
        fs::remove(testDir / "profile.json");
        for (const auto* directory : {"index", "retrieval", "deletion"}) {
            fs::remove(testDir / directory / "chunks.json");
            fs::remove(testDir / directory / "meta.json");
            fs::remove(testDir / directory);
        }
        fs::remove(testDir);
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }

    return 0;
}




