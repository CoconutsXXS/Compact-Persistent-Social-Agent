window.addEventListener("load", () =>
{
    if(!window.wx || !window.wx.postMessage)
    { console.error("WX not present, bad environnement!") }

    const messageContainer = document.getElementById("messages-container");
    const samplerData = 
    {
        greedy: false,
        temperature: 0.7,
        top_p: 0.9,
        min_p: 0.1,
        top_k: 50,
        use_penality: false,
        penalty_last_n: 128,
        penalty_repeat: 1.5,
        penalty_freq: 1.7,
        penalty_present: 0.98,
        use_typical: false,
        typical: 0.95,
        use_mirostat: false,
        irostat_seed: -1,
        mirostat_tau: 5.0,
        mirostat_eta: 0.2,
        use_random: true,
        random_seed: -1
    }
    const formattingData =
    {
        begin: "<|begin_of_text|>",
        turn_start: "<|start_header_id|>",
        separator: "<|end_header_id|>",
        separator_with_eot: true,
        break_after_separator: true,
        turn_end: "<|eot_id|>",
        break_after_turn: false,
        system: "system",
        user: "user",
        ai: "assistant"
    }

    // Messages
    function backendMessage(name, content)
    {
        window.wx.postMessage(JSON.stringify({name, content}));
    }

    function buildChat()
    {
        var chat = [];

        if(document.getElementById("system-prompt").value.length > 0)
        { chat.push({role: 0, content: document.getElementById("system-prompt").value}); }

        for(const e of messageContainer.querySelectorAll("p.message"))
        {
            chat.push({role: e.hasAttribute("ai") ? 2 : 1, content: e.innerText})
        }

        return chat;
    }

    window.sendMessage = (content = "", role = "user") =>
    {
        const p = document.createElement("p");
        p.innerText = content;
        p.className = "message"
        p.setAttribute(role, "");
        p.setAttribute("contenteditable", "");

        messageContainer.append(p);
        messageContainer.scrollTo(0, messageContainer.scrollHeight)
    }

    window.writeAIMessage = (text = "") =>
    {
        const list = messageContainer.querySelectorAll("p.message[ai]");
        const latest = list.item(list.length-1);
        if(!latest) { console.error("Latest AI message not found, cannot write..."); return; }

        latest.innerText += text;
        messageContainer.scrollTo(0, messageContainer.scrollHeight)
    }

    const messageInput = document.querySelector("#new-message-container > p");
    messageInput.addEventListener("keydown", (ev) =>
    {
        if(ev.key == "Enter" && !ev.shiftKey)
        {
            window.sendMessage(messageInput.innerText, "user");
            messageInput.innerText = "";

            backendMessage("inference", {
                chat: buildChat(),
                samplerData,
                formattingData
            });

            ev.preventDefault();
        }
    })

    // Sampler
    const samplerParametersContainer = document.getElementById("sampler-parameters-container")
    function openSamplerParameters()
    {
        samplerParametersContainer.style.display = 'block';

        // Allign
        for(const [k, v] of Object.entries(samplerData))
        {
            const e = samplerParametersContainer.querySelector(`div[sampler-param="${k}"]`);
            if(!e) { continue; }
            
            switch(typeof v)
            {
                case "boolean":
                {
                    e.querySelector('input[type="checkbox"]').checked = v;
                    e.querySelector('input[type="checkbox"]').oninput = () =>
                    {
                        samplerData[k] = e.querySelector('input[type="checkbox"]').checked;
                    }
                    break;
                }
                case "number":
                {
                    e.querySelector('input[type="text"]').value = e.querySelector('input[type="range"]').value = v;

                    e.querySelector('input[type="text"]').oninput = () =>
                    {
                        e.querySelector('input[type="range"]').value = samplerData[k] = Number(e.querySelector('input[type="text"]').value);
                    }
                    e.querySelector('input[type="range"]').oninput = () =>
                    {
                        e.querySelector('input[type="text"]').value = e.querySelector('input[type="range"]').value = samplerData[k] = Number(e.querySelector('input[type="range"]').value);
                    }

                    break;
                }
            }
        }

        samplerParametersContainer.querySelector("button:first-of-type").onclick = () =>
        { samplerParametersContainer.style.display = 'none'; }
    }

    document.getElementById("open-sampler-parameters").addEventListener("click", () => {openSamplerParameters()});

    // Formatting
    const formattingParametersContainer = document.getElementById("formatting-parameters-container")
    function openFormattingParameters()
    {
        formattingParametersContainer.style.display = 'block';

        // Allign
        for(const [k, v] of Object.entries(formattingData))
        {
            const e = formattingParametersContainer.querySelector(`div[formatting-param="${k}"]`);
            if(!e) { continue; }
            
            switch(typeof v)
            {
                case "boolean":
                {
                    e.querySelector('input[type="checkbox"]').checked = v;
                    e.querySelector('input[type="checkbox"]').oninput = () =>
                    {
                        formattingData[k] = e.querySelector('input[type="checkbox"]').checked;
                    }
                    break;
                }
                case "string":
                {
                    e.querySelector('input[type="text"]').value = v;
                    e.querySelector('input[type="text"]').oninput = () =>
                    {
                        formattingData[k] = e.querySelector('input[type="text"]').value;
                    }
                }
            }
        }

        formattingParametersContainer.querySelector("button:first-of-type").onclick = () =>
        { formattingParametersContainer.style.display = 'none'; }
    }

    document.getElementById("open-formatting-parameters").addEventListener("click", () => {openFormattingParameters()});
})