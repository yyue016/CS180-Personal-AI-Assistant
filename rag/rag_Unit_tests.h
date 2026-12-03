#pragma once

#include <cstddef>
#include <string>
#include <vector>

class ProfileStore;
class RagContext;
class RagIngest;
class RagRetrieve;
class RagStore;
struct Chunk;
struct Document;
struct UserProfile;
struct searchresult;

// test for correctly splitting text into chunks and checks the expected sizes and contents.
void test_ChunkSplitting(
    std::size_t inputBytes,
    const std::vector<std::size_t>& expectedChunkSizes);

// test for validating document input and checking the validation error.
void test_Ingest_InputValidation(
    Document doc,
    const std::string& expectedError);

// Checks chunk order, metadata, text, and embeddings for a valid document.
void testIngest_ValidDocument(
    RagIngest& ingest,
    Document doc,
    const std::vector<std::string>& expectedTexts,
    const std::vector<std::vector<float>>& expectedEmbeddings);

// Checks a calculated cosine similarity against the expected score.
void test_CosineSimilarity(
    const std::vector<float>& left,
    const std::vector<float>& right,
    float expectedScore,
    float tolerance);

// Checks the ranked results and their metadata for a configured retriever.
void test_Retrieval(
    RagRetrieve& retriever,
    const std::string& question,
    int topK,
    float minScore,
    const std::vector<searchresult>& expectedResults,
    float scoreTolerance);

// Checks the exact context text, including source labels and truncation.
void test_ContextConstruction(
    const RagContext& context,
    const std::vector<searchresult>& results,
    const std::string& expectedContext);

// Checks required and forbidden fragments in the generated prompt.
// wether the unexpected things has appeared or we are missing the expected things in the prompt.
void test_PromptConstruction(
    const RagContext& context,
    const std::string& question,
    const std::vector<searchresult>& results,
    const UserProfile& profile,
    const std::vector<std::string>& expectedFragments,
    const std::vector<std::string>& unexpectedFragments);

// Saves chunks and verifies that a separate reader loads the same data.
void test_IndexSaveLoad(
    RagStore& writer,
    const RagStore& reader,
    const std::vector<Chunk>& chunks);

// Checks the deletion result and the chunks left in the index.
void test_DocumentDeletion(
    RagStore& store,
    const std::string& docId,
    bool expectedDeleted,
    const std::vector<Chunk>& expectedRemainingChunks);

// Saves a profile and verifies that a separate reader loads its fields.
void test_ProfileSaveLoad(
    const ProfileStore& writer,
    const ProfileStore& reader,
    const UserProfile& profile);


