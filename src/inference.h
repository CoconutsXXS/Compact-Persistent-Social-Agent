#pragma once

#include <functional>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

extern "C" {
#include "llama.h"
}

// Sampler
class SamplerData
{
    public:
        using Value = std::variant<double, bool>;

        Value& operator[](const std::string& key)
        {
            return props[key];
        }

        SamplerData();
        ~SamplerData();

        bool greedy = false;

        float temperature = 0.7f;

        float top_p = 0.9f;
        float min_p = 0.1f;
        size_t min_keep = 8;

        int top_k = 50;

        bool use_penality = false;
        int penalty_last_n = 128;
        float penalty_repeat = 1.5f;
        float penalty_freq = 1.7f;
        float penalty_present = 0.98f;

        bool use_typical = false;
        float typical = 0.95f;

        bool use_mirostat = false;
        int mirostat_seed = -1;
        float mirostat_tau = 5.0f;
        float mirostat_eta = 0.2f;

        bool use_random = true;
        int random_seed = -1;

        llama_sampler* create_sampler();

    private:
        std::unordered_map<std::string, Value> props;
};

// Context
struct Turn
{
    std::string role;
    std::string content;
    bool eot = true;
    bool command = false;
};

class ContextFormatter
{
    public:
        using Value = std::variant<double, bool>;

        Value& operator[](const std::string& key)
        {
            return props[key];
        }

        std::string begin = "<|begin_of_text|>";
        std::string turn_start = "<|start_header_id|>";
        std::string separator = "<|end_header_id|>";
        bool separator_with_eot = true;
        bool break_after_separator = true;
        std::string turn_end = "<|eot_id|>";
        bool break_after_turn = false;

        std::string system = "system";
        std::string user = "user";
        std::string ai = "assistant";

        std::string format(const std::vector<Turn>& turns) const
        {
            std::string result = this->begin;

            for (const Turn& t : turns)
            {
                std::string role_name = t.role;
                if (role_name == "system") role_name = this->system;
                if (role_name == "user") role_name = this->user;
                if (role_name == "ai") role_name = this->ai;

                result += this->turn_start + role_name;

                if(t.eot || this->separator_with_eot)
                {
                    result += this->separator;
                    if(break_after_separator) { result += "\n"; }
                }
                result += t.content;
                if(t.eot)
                {
                    result += this->turn_end;
                    if(break_after_turn) { result += "\n"; }
                }
            }

            return result;
        }

    private:
        std::unordered_map<std::string, Value> props;
};

// Inference
class InferenceManager
{
    public:
        explicit InferenceManager(const std::string& model_path, const int& gpu_layers = 99);
        ~InferenceManager();

        std::string inference(
            const std::string& prompt,
            const int& n_predict,
            SamplerData& sampler_data,
            const std::function<bool(const std::string&)>& callback
        );

        void free_sample();
        bool unvalid = false;

    private:
        bool ggml_backend_loaded = false;
        llama_model* model = nullptr;
        llama_sampler* smpl = nullptr;
        const llama_vocab* vocab = nullptr;
};