(function () {
    const path = window.location.pathname.replace(/\/+$/, "") || "/";
    const isChatHome = path === "/" || path.endsWith("index.html");

    // Desktop window opens http://127.0.0.1:8080/ instead of using index as first page
    if (isChatHome && !localStorage.getItem("profileCreated")) {
        window.location.replace("profile.html");
    }
})();

document.addEventListener("DOMContentLoaded", function () {
    const input = document.getElementById("messageInput");
    const button = document.getElementById("sendButton");
    const chat = document.getElementById("chatMessages");
    const fileUpload = document.getElementById("fileUpload");

    if (!input || !button || !chat) return;

    const currentModel = document.getElementById("currentModel");
    const model = localStorage.getItem("aiModel");

    if (currentModel) {
        currentModel.textContent = "Model: " + (model || "None");
    }

    function appendBubble(text, isUser, sources) {
        const wrapper = document.createElement("div");
        wrapper.className = "d-flex " + (isUser ? "justify-content-end" : "justify-content-start");

        const bubble = document.createElement("div");
        bubble.className = isUser ? "alert alert-primary" : "alert alert-secondary";
        bubble.style.overflowWrap = "anywhere";
        bubble.style.maxWidth = "90%";
        bubble.textContent = text;

        if (sources && sources.length) {
            const sourceLine = document.createElement("div");
            sourceLine.className = "small text-muted mt-2";
            sourceLine.textContent =
                "Sources: " +
                sources
                    .map(function (s) {
                        return s.source || "document";
                    })
                    .join(", ");
            bubble.appendChild(sourceLine);
        }

        wrapper.appendChild(bubble);
        chat.appendChild(wrapper);
        chat.scrollTop = chat.scrollHeight;
    }

    function readProfile() {
        return {
            displayName: localStorage.getItem("displayName") || "",
            language: localStorage.getItem("language") || "",
            responseTone: localStorage.getItem("responseTone") || "",
            answerLength: localStorage.getItem("answerLength") || "",
            examplePreferences: localStorage.getItem("examplePreferences") || ""
        };
    }

    async function sendMessage() {
        const message = input.value.trim();
        if (!message) return;

        const selectedModel = localStorage.getItem("aiModel") || "";
        if (!selectedModel) {
            alert("Select and download a model in Settings first.");
            return;
        }

        appendBubble(message, true);
        input.value = "";
        input.focus();

        button.disabled = true;
        const original = button.textContent;
        button.textContent = "Thinking...";

        try {
            const response = await fetch("/api/chat", {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify({
                    message: message,
                    model: selectedModel,
                    profile: readProfile()
                })
            });

            const result = await response.json().catch(function () {
                return {};
            });

            if (!response.ok) {
                throw new Error(result.error || "Chat request failed");
            }

            appendBubble(result.reply || "(empty reply)", false, result.sources || []);
        } catch (error) {
            console.error(error);
            appendBubble(
                "Error: " + (error && error.message ? error.message : error),
                false
            );
        } finally {
            button.disabled = false;
            button.textContent = original;
            input.focus();
        }
    }

    button.addEventListener("click", sendMessage);

    input.addEventListener("keydown", function (event) {
        if (event.key === "Enter") {
            event.preventDefault();
            sendMessage();
        }
    });

    if (fileUpload) {
        fileUpload.addEventListener("change", async function () {
            const file = fileUpload.files && fileUpload.files[0];
            if (!file) return;

            const name = file.name.toLowerCase();
            if (!/\.(txt|md|csv|log)$/.test(name)) {
                alert("RAG upload currently supports .txt, .md, .csv, and .log files.");
                fileUpload.value = "";
                return;
            }

            const formData = new FormData();
            formData.append("file", file);

            appendBubble("Uploading \"" + file.name + "\" into the RAG library.", false);

            try {
                const response = await fetch("/api/docs/upload", {
                    method: "POST",
                    body: formData
                });
                const result = await response.json().catch(function () {
                    return {};
                });
                if (!response.ok) {
                    throw new Error(result.error || "Upload failed");
                }
                appendBubble("Added \"" +(result.name || file.name) +"\" (" +(result.chunkCount || 0) + " chunks). Later answers will semantically search this file.",false);
            } catch (error) {
                console.error(error);
                appendBubble(
                    "Upload failed: " + (error && error.message ? error.message : error),
                    false
                );
            } finally {
                fileUpload.value = "";
            }
        });
    }
});
