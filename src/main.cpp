#include <wx/wx.h>
#include <wx/richtext/richtextctrl.h>
#include <wx/weakref.h>
#include <wx/webview.h>
#include <wx/filename.h>
#include <wx/filedlg.h>
#include <wx/display.h>

#include <nlohmann/json.hpp>
using json = nlohmann::json;

#include <cstddef>
#include <thread>
#include <string>

#include "inference.h"
#include "resources.h"


namespace resources
{
    extern const char style_css[];
    extern const char chat_html[];
    extern const char chat_js[];
}

static const std::vector<std::string> roleNames = {"system", "user", "ai"};

enum
{
    ID_NEW = wxID_HIGHEST + 1,
    ID_OPEN
};

class PlaygroundChatFrame : public wxFrame
{
public:
    PlaygroundChatFrame() : wxFrame(nullptr, wxID_ANY, "Prototype", wxPoint(wxDisplay().GetClientArea().GetWidth()/2 - 1920/4, wxDisplay().GetClientArea().GetHeight()/2 - 1080/4), wxSize(1920/2, 1080/2))
    {
        // Menu Bar
        wxMenuBar* menuBar = new wxMenuBar();

        wxMenu* menuFile = new wxMenu();
        menuFile->Append(ID_NEW, "&New AI...\tCtrl-N", "Create a new conversation");
        menuFile->Append(ID_OPEN, "&Open...\tCtrl-O", "Open an existing AI from a file");
        menuFile->AppendSeparator();
        menuFile->Append(wxID_EXIT, "E&xit\tAlt-F4", "Quit the application");
        menuBar->Append(menuFile, "&File");

        wxMenu* menuHelp = new wxMenu();
        menuHelp->Append(wxID_ABOUT, "&About", "About this application");
        menuBar->Append(menuHelp, "&Help");

        SetMenuBar(menuBar);
        CreateStatusBar();

        Bind(wxEVT_MENU, &PlaygroundChatFrame::OnNew, this, ID_NEW);
        Bind(wxEVT_MENU, &PlaygroundChatFrame::OnOpen, this, ID_OPEN);
        Bind(wxEVT_MENU, &PlaygroundChatFrame::OnExit, this, wxID_EXIT);
        Bind(wxEVT_MENU, &PlaygroundChatFrame::OnAbout, this, wxID_ABOUT);

        // Web Panel
        auto* panel = new wxPanel(this);
        auto* rootSizer = new wxBoxSizer(wxVERTICAL);

        web = wxWebView::New(panel, wxID_ANY);

        std::string html = resources::chat_html;
        html += "<style>" + std::string(resources::style_css) + "</style>";
        html += "<script>" + std::string(resources::chat_js) + "</script>";
        web->SetPage(html, "");

        web->AddScriptMessageHandler("wx");
        web->Bind(wxEVT_WEBVIEW_SCRIPT_MESSAGE_RECEIVED, &PlaygroundChatFrame::OnWebMessage, this);
        
        rootSizer->Add(web, 1, wxEXPAND);
        panel->SetSizer(rootSizer);

        SetStatusText("No model loaded");
    }

    void LoadModel(std::string path)
    {
        if(inferenceManager) { inferenceManager->free_sample(); inferenceManager.reset(); }

        std::cout << path << std::endl;

        std::thread([this, path]
        {
            auto manager = std::make_shared<InferenceManager>(path);

            wxTheApp->CallAfter([this, manager]
            {
                if(manager->unvalid)
                {
                    SetStatusText("No model loaded");
                    wxMessageBox("Failed to load model");
                }
                else
                {
                    inferenceManager = manager;
                    SetStatusText("Ready");
                    inferenceManager = std::move(manager);
                }
            });
        }).detach();

        SetStatusText("Loading model...");
    }

private:
    wxWebView* web = nullptr;

    std::shared_ptr<InferenceManager> inferenceManager;

    std::shared_ptr<std::jthread> inferenceWorker;

private:
    void OnWebMessage(wxWebViewEvent& evt)
    {
        wxString raw = evt.GetString();
        std::string utf8 = std::string(raw.utf8_str());
        json j = json::parse(utf8);

        const std::string name = j.value("name", "");

        
        if(name=="inference")
        {
            if(!inferenceManager)
            { wxMessageBox("Please load a model first"); return; }

            // Context Formatting
            std::vector<Turn> turns;
            for (const auto& message : j["content"]["chat"])
            {
                turns.push_back
                (Turn({
                    .role =  roleNames[message.value<int>("role", 0)],
                    .content =  message.value<std::string>("content", "")
                }));
            }
            turns.push_back
            (Turn({
                .role =  roleNames[2],
                .content = "",
                .eot = false
            }));


            ContextFormatter formatter;
            if(!j["content"].is_null() && !j["content"]["samplerData"].is_null() && j["content"]["formattingData"].is_object())
            {
                for (const auto& [key, value] : j["content"]["formattingData"].items())
                {
                    if(key=="begin"){formatter.begin=value.get<std::string>();}
                    if(key=="turn_start"){formatter.turn_start=value.get<std::string>();}
                    if(key=="separator"){formatter.separator=value.get<std::string>();}
                    if(key=="separator_with_eot"){formatter.separator_with_eot=value.get<bool>();}
                    if(key=="break_after_separator"){formatter.break_after_separator=value.get<bool>();}
                    if(key=="turn_end"){formatter.turn_end=value.get<std::string>();}
                    if(key=="break_after_turn"){formatter.break_after_turn=value.get<bool>();}
                    if(key=="system"){formatter.system=value.get<std::string>();}
                    if(key=="user"){formatter.user=value.get<std::string>();}
                    if(key=="ai"){formatter.ai=value.get<std::string>();}
                }
            }
            const std::string prompt = formatter.format(turns);
            std::cout << prompt << std::endl;


            wxWeakRef<wxWebView> webWeak(web);

            inferenceWorker = std::make_shared<std::jthread>([prompt, webWeak, j, this](std::stop_token st)
                {
                    wxTheApp->CallAfter([webWeak]()
                    {
                        if (auto web = webWeak.get())
                        { web->RunScript("window.sendMessage('', 'ai');"); }
                    });

                    // Sampler
                    SamplerData sampler;

                    if(!j["content"].is_null() && !j["content"]["samplerData"].is_null() && j["content"]["samplerData"].is_object())
                    {
                        for (const auto& [key, value] : j["content"]["samplerData"].items())
                        {
                            if(key=="greedy"){sampler.greedy=value.get<bool>();}
                            if(key=="temperature"){sampler.temperature=value.get<float>();}
                            if(key=="top_p"){sampler.top_p=value.get<float>();}
                            if(key=="min_p"){sampler.min_p=value.get<float>();}
                            if(key=="top_k"){sampler.top_k=value.get<int>();}
                            if(key=="use_penality"){sampler.use_penality=value.get<bool>();}
                            if(key=="penalty_last_n"){sampler.penalty_last_n=value.get<int>();}
                            if(key=="penalty_repeat"){sampler.penalty_repeat=value.get<float>();}
                            if(key=="penalty_freq"){sampler.penalty_freq=value.get<float>();}
                            if(key=="penalty_present"){sampler.penalty_present=value.get<float>();}
                            if(key=="use_typical"){sampler.use_typical=value.get<bool>();}
                            if(key=="typical"){sampler.typical=value.get<float>();}
                            if(key=="use_mirostat"){sampler.use_mirostat=value.get<bool>();}
                            if(key=="mirostat_seed"){sampler.mirostat_seed=value.get<int>();}
                            if(key=="mirostat_tau"){sampler.mirostat_tau=value.get<float>();}
                            if(key=="mirostat_eta"){sampler.mirostat_eta=value.get<float>();}
                            if(key=="use_random"){sampler.use_random=value.get<bool>();}
                            if(key=="random_seed"){sampler.random_seed=value.get<int>();}
                        }
                    }
                    
                    inferenceManager->inference(prompt, 256, sampler, [webWeak, st](std::string s) mutable -> bool
                        {
                            if(st.stop_requested()) { return false;}
                            if(s == "END_OF_GENERATION") { return false;}

                            wxTheApp->CallAfter([webWeak, s]()
                            {
                                if (auto web = webWeak.get())
                                { web->RunScript("window.writeAIMessage(`" + EscapeJS(s) + "`);"); }
                            });

                            return true;
                        }
                    );
                }
            );
        }
    }

    void OnSend(wxCommandEvent&)
    {
        // std::thread([this]()
        // {
        //     inferenceManager->inference(promptCopy, 256, sampler, [chatWeak](std::string s)
        //         {
        //             if(s == "END_OF_GENERATION") { return false; }

        //             wxTheApp->CallAfter([chatWeak, s]()
        //             {
        //                 if(!chatWeak) { return; }

        //                 chatWeak->WriteText(wxString::FromUTF8(s));
        //                 chatWeak->ShowPosition(chatWeak->GetLastPosition());
        //             });

        //             return true;
        //         }
        //     );

        //     wxTheApp->CallAfter([chatWeak]() { chatWeak->Newline(); });
        // }).detach();
    }

    void OnNew(wxCommandEvent&)
    {
        
    }
    void OnOpen(wxCommandEvent&)
    {
        wxFileDialog openFileDialog(this, "Open file", "", "", "GPT-Generated Unified Format (*.gguf)|*.gguf", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
        if (openFileDialog.ShowModal() == wxID_CANCEL) { return; }

        LoadModel(openFileDialog.GetPath().ToStdString());
    }
    void OnAbout(wxCommandEvent&)
    {
        wxMessageBox("Prototype...", "About", wxOK | wxICON_INFORMATION, this);
    }
    void OnExit(wxCommandEvent&)
    {
        if(inferenceManager) { inferenceManager->free_sample(); inferenceManager.reset(); }
        Close();
    }


    static std::string EscapeJS(const std::string& s)
    {
        std::string out;
        out.reserve(s.size());

        for (char c : s)
        {
            switch (c)
            {
                case '\\': out += "\\\\"; break;
                case '`':  out += "\\`"; break;
                case '"':  out += "\\\""; break;
                case '\n': out += "\\n"; break;
                case '\r': break;
                default: out += c;
            }
        }
        return out;
    }
};

class MyApp : public wxApp
{
public:
    bool OnInit() override
    {
        auto* frame = new PlaygroundChatFrame();
        frame->Show();
        return true;
    }
};

wxIMPLEMENT_APP(MyApp);