#include "inference.h"

#include <cassert>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

extern "C" {
#include "llama.h"
}

static void my_null_log_cb(enum ggml_log_level, const char *, void *) {
    // no logs
}

SamplerData::SamplerData() {}
SamplerData::~SamplerData() {}

llama_sampler *SamplerData::create_sampler()
{
    auto sparams = llama_sampler_chain_default_params();
    sparams.no_perf = true;

    llama_sampler *sampler = llama_sampler_chain_init(sparams);
    const size_t min_keep = 8;

    if (this->greedy) {
        llama_sampler_chain_add(sampler, llama_sampler_init_greedy());
        return sampler;
    }

    if (this->use_mirostat) {
        llama_sampler_chain_add(
            sampler,
            llama_sampler_init_mirostat_v2(
                this->mirostat_seed,
                this->mirostat_tau,
                this->mirostat_eta
            )
        );
        return sampler;
    }

    llama_sampler_chain_add(sampler, llama_sampler_init_temp(this->temperature));
    llama_sampler_chain_add(sampler, llama_sampler_init_top_p(this->top_p, min_keep));
    llama_sampler_chain_add(sampler, llama_sampler_init_min_p(this->min_p, min_keep));
    llama_sampler_chain_add(sampler, llama_sampler_init_top_k(this->top_k));

    if (this->use_typical) {
        llama_sampler_chain_add(sampler, llama_sampler_init_typical(this->typical, min_keep));
    }

    if (this->use_penality) {
        llama_sampler_chain_add(
            sampler,
            llama_sampler_init_penalties(
                this->penalty_last_n,
                this->penalty_repeat,
                this->penalty_freq,
                this->penalty_present
            )
        );
    }

    if (this->use_random) {
        llama_sampler_chain_add(sampler, llama_sampler_init_dist(this->random_seed));
    }

    return sampler;
}

struct LlamaContextDeleter {
    void operator()(llama_context *ctx) const noexcept {
        if (ctx) {
            llama_free(ctx);
        }
    }
};

InferenceManager::InferenceManager(const std::string& model_path, const int& gpu_layers)
{
    static bool backend_initialized = false;
    if (!backend_initialized) {
        llama_backend_init();
        backend_initialized = true;
    }

    llama_log_set((ggml_log_callback)my_null_log_cb, nullptr);

    llama_model_params model_params = llama_model_default_params();
    model_params.n_gpu_layers = gpu_layers;

    std::fprintf(stderr, (model_path+"\n").c_str(), __func__);

    this->model = llama_model_load_from_file(model_path.c_str(), model_params);
    if (this->model == nullptr) {
        std::fprintf(stderr, "Unable to load model: %s\n", model_path.c_str());
        this->unvalid = true;
        return;
    }

    this->vocab = llama_model_get_vocab(this->model);
}

InferenceManager::~InferenceManager()
{
    if (this->smpl) {
        llama_sampler_free(this->smpl);
        this->smpl = nullptr;
    }

    if (this->model) {
        llama_model_free(this->model);
        this->model = nullptr;
        this->vocab = nullptr;
    }
}

void InferenceManager::free_sample()
{
    if (this->smpl) {
        llama_sampler_free(this->smpl);
        this->smpl = nullptr;
    }
}

std::string InferenceManager::inference(const std::string& prompt,const int& n_predict,SamplerData& sampler_data,const std::function<bool(const std::string&)>& callback)
{
    if (!this->model || !this->vocab) {
        std::fprintf(stderr, "%s: model is not loaded\n", __func__);
        return {};
    }

    const int n_prompt =
        -llama_tokenize(this->vocab, prompt.c_str(), (int)prompt.size(), nullptr, 0, true, true);

    if (n_prompt <= 0) {
        std::fprintf(stderr, "%s: failed to size prompt token buffer\n", __func__);
        return {};
    }

    std::vector<llama_token> prompt_tokens(n_prompt);
    if (llama_tokenize(
            this->vocab,
            prompt.c_str(),
            (int)prompt.size(),
            prompt_tokens.data(),
            (int)prompt_tokens.size(),
            true,
            true
        ) < 0) {
        std::fprintf(stderr, "%s: failed to tokenize the prompt\n", __func__);
        return {};
    }

    llama_context_params ctx_params = llama_context_default_params();
    ctx_params.n_ctx = n_prompt + n_predict + 16;
    ctx_params.n_batch = ctx_params.n_ctx;
    ctx_params.no_perf = true;

    std::unique_ptr<llama_context, LlamaContextDeleter> ctx(
        llama_init_from_model(this->model, ctx_params)
    );

    if (!ctx) {
        std::fprintf(stderr, "%s: failed to create llama_context\n", __func__);
        return {};
    }

    llama_set_n_threads(ctx.get(), 16, 16);

    if (!this->smpl) {
        this->smpl = sampler_data.create_sampler();
        assert(this->smpl != nullptr);
    }

    llama_batch batch = llama_batch_get_one(prompt_tokens.data(), (int)prompt_tokens.size());

    std::string result;
    int generated = 0;

    while (generated < n_predict) {
        if (llama_decode(ctx.get(), batch) != 0) {
            std::fprintf(stderr, "%s: llama_decode failed\n", __func__);
            break;
        }

        llama_token new_token_id = llama_sampler_sample(this->smpl, ctx.get(), -1);

        if (llama_vocab_is_eog(this->vocab, new_token_id)) {
            if (callback) {
                callback("END_OF_GENERATION");
            }
            break;
        }

        char buf[128];
        int n = llama_token_to_piece(this->vocab, new_token_id, buf, sizeof(buf), 0, true);
        if (n < 0) {
            std::fprintf(stderr, "%s: failed to convert token to piece\n", __func__);
            break;
        }

        std::string piece(buf, n);
        result += piece;

        if (callback && !callback(piece)) {
            break;
        }

        batch = llama_batch_get_one(&new_token_id, 1);
        ++generated;
    }

    return result;
}