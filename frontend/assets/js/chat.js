if (window.location.pathname.endsWith("index.html")) {
    if (!localStorage.getItem("profileCreated")) {
        window.location.replace("profile.html");
    }
}

document.addEventListener("DOMContentLoaded", function () {
    const input = document.getElementById("messageInput");
    const button = document.getElementById("sendButton");
    const chat = document.getElementById("chatMessages");

    if (!input || !button || !chat) return;

    const currentModel = document.getElementById("currentModel");
    const model = localStorage.getItem("aiModel");

    if (model) {
        currentModel.textContent = "Model: " + model;
    } else {
        currentModel.textContent = "Model: None";
    }

    function sendMessage() {
        const message = input.value.trim();

        if (!message) return;

        const wrapper = document.createElement("div");
        wrapper.className = "d-flex justify-content-end";

        const bubble = document.createElement("div");
        bubble.className = "alert alert-primary";
        bubble.style.overflowWrap = "anywhere";
        bubble.textContent = message;

        wrapper.appendChild(bubble);
        chat.appendChild(wrapper);

        input.value = "";
        chat.scrollTop = chat.scrollHeight;
        input.focus();
    }

    button.addEventListener("click", sendMessage);

    input.addEventListener("keydown", function (event) {
        if (event.key === "Enter") {
            event.preventDefault();
            sendMessage();
        }
    });
});
