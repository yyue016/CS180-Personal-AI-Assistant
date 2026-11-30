document.addEventListener("DOMContentLoaded", function () {
    const fields = [
        "displayName",
        "language",
        "responseTone",
        "answerLength",
        "examplePreferences",
        "aiModel"
    ];

    const saveButton = document.getElementById("saveSettings");
    const modelSelect = document.getElementById("aiModel");
    const downloadButton = document.getElementById("downloadModel");

    if (!saveButton || !modelSelect) return;

    const form = document.getElementById("settingsForm");

    if (form) {
        form.addEventListener("submit", function (event) {
            event.preventDefault();
        });
    }

    fields.forEach(function (id) {
        const element = document.getElementById(id);
        const savedValue = localStorage.getItem(id);

        if (element && savedValue !== null) {
            element.value = savedValue;
        }
    });

    async function loadModels() {
        modelSelect.disabled = true;
        saveButton.disabled = true;
        if (downloadButton) downloadButton.disabled = true;

        try {
            const response = await fetch("/api/models");
            if (!response.ok) {
                throw new Error("Failed to load models");
            }

            const models = await response.json();
            modelSelect.innerHTML = "";
            modelSelect.add(new Option("None", ""));

            models.forEach(function (model) {
                const option = document.createElement("option");
                option.value = model.name;
                option.textContent = model.name + " - " + model.compatibility;
                option.dataset.compatibility = model.compatibility;
                modelSelect.appendChild(option);
            });

            modelSelect.value = localStorage.getItem("aiModel") || "";
            if (modelSelect.selectedIndex === -1) {
                modelSelect.value = "";
            }
        } catch (error) {
            console.error(error);
            alert("Failed to load models from backend.");
        } finally {
            modelSelect.disabled = false;
            saveButton.disabled = false;
            if (downloadButton) downloadButton.disabled = false;
        }
    }

    modelSelect.addEventListener("change", function () {
        const selected = modelSelect.options[modelSelect.selectedIndex];
        if (!selected) return;
        const compatibility = selected.dataset.compatibility;
        if (compatibility === "Limited" || compatibility === "Not Recommended") {
            alert("WARNING: This model may run slowly or fail on your computer.");
        }
    });

    if (downloadButton) {
        downloadButton.addEventListener("click", function () {
            const model = modelSelect.value;
            if (!model) {
                alert("Select a model first.");
                return;
            }
            alert(
                "Download for \"" + model + "\" is not wired to the backend yet.\n" +
                "You can run: ollama pull " + model
            );
        });
    }

    saveButton.addEventListener("click", function () {
        fields.forEach(function (id) {
            const element = document.getElementById(id);

            if (element) {
                localStorage.setItem(id, element.value);
            }
        });

        alert("Settings saved successfully!");
    });

    loadModels();
});
