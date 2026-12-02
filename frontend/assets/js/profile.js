document.addEventListener("DOMContentLoaded", function () {
    const saveButton = document.getElementById("saveProfile");
    const form = document.getElementById("profileForm");

    if (!saveButton) return;

    const fields = [
        "displayName",
        "language",
        "responseTone",
        "answerLength",
        "examplePreferences"
    ];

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

    saveButton.addEventListener("click", async function () {
        const profile = {};
        fields.forEach(function (id) {
            const element = document.getElementById(id);
            if (element) {
                profile[id] = element.value;
                localStorage.setItem(id, element.value);
            }
        });

        localStorage.setItem("profileCreated", "true");

        try {
            await fetch("/api/profile", {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify(profile)
            });
        } catch (error) {
            console.error(error);
        }

        window.location.href = "index.html";
    });
});
