# How Do Local Files Help Answer Questions?

## What Are Local Files?

Local files are documents stored on the user's device, such as course notes, quiz guides, and project documents. They can store everywhere. The user chooses which files to add to the assistant's approved collection.

## What Role Do Local Files Play?

The local files is going to act as the parimary source of references for AI to consider. AI will investigate the local files and generating answers or summaries based on them. The output range is then narrowed instead of generating the response from the internet. 

The editable profile guides how the assistant presents the result, including its language, tone, and length.

## How Local Files Help

In our planned workflow, when user add a local file, through user throw in the file directly, or selected the certain route, the AI reads the text and cut the texts into searchable text chunks of a certain length link and indexes them to the file name for later use. Before generating, users can click to select their own preferences on the style of the output.

### Answer a Specific Question

For answer a question, the retrieval-augmented generation (RAG) compares the meaning of the question with the indexed passages. The app gives the most relevant excerpts and the question to the language model, so it can answer using those excerpts and cite the source. At the output, it alter the way through reading the pre-stored editabel profile.

### Summarize a Document

When the user asks for a summary of a selected file, the assistant selects that file, read it and generate the summary. At the same time, alter the output according to teh editabel profile page.

### Create a Personalized Plan

The assistant can combine details from several approved files. It can look up the pre-saved local fils or chunks to build a plan. For example, if the local file contain a document of a quiz guide, the AI can use it to identify the topics  and extract those excerpts to prioritize it. The pre-savd preferences can help AI to alter the output.




