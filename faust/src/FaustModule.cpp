// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "mainspring/FaustModule.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <mutex>
#include <vector>

#include "faust/dsp/interpreter-dsp.h"

namespace mainspring {

namespace {

// libfaust's compiler and factory cache are not thread safe.
std::mutex& faustMutex() {
    static std::mutex m;
    return m;
}

std::string& librariesPath() {
    static std::string p = MAINSPRING_FAUST_LIBRARIES_DIR;
    return p;
}

class FaustModule final : public Processor {
public:
    FaustModule(interpreter_dsp_factory* factory, interpreter_dsp* dsp, std::string name)
        : factory_(factory), dsp_(dsp), name_(std::move(name)) {
        inputs_ = dsp_->getNumInputs();
        outputs_ = dsp_->getNumOutputs();
    }

    ~FaustModule() override {
        std::lock_guard<std::mutex> lock(faustMutex());
        delete dsp_;
        deleteInterpreterDSPFactory(factory_);
    }

    void prepare(double sampleRate, int maxBlockSize) override {
        if (sampleRate != sampleRate_) {
            dsp_->init(static_cast<int>(sampleRate));
            sampleRate_ = sampleRate;
        }
        const int n = std::max(1, maxBlockSize);
        inBufs_.assign(static_cast<size_t>(std::max(inputs_, 1)), std::vector<float>(n, 0.0f));
        outBufs_.assign(static_cast<size_t>(std::max(outputs_, 1)), std::vector<float>(n, 0.0f));
        inPtrs_.clear();
        outPtrs_.clear();
        for (auto& b : inBufs_) inPtrs_.push_back(b.data());
        for (auto& b : outBufs_) outPtrs_.push_back(b.data());
        maxBlock_ = n;
    }

    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent>,
                 const TimeInfo&) override {
        const int n = std::min(numFrames, maxBlock_);
        // Feed inputs: channel by channel, or a mono mix for a mono module.
        for (int i = 0; i < inputs_; ++i) {
            float* dst = inPtrs_[static_cast<size_t>(i)];
            if (inputs_ == 1 && numChannels >= 2) {
                for (int s = 0; s < n; ++s) dst[s] = 0.5f * (audio[0][s] + audio[1][s]);
            } else {
                std::memcpy(dst, audio[std::min(i, numChannels - 1)], sizeof(float) * static_cast<size_t>(n));
            }
        }
        dsp_->compute(n, inPtrs_.data(), outPtrs_.data());
        if (outputs_ == 0) return;
        for (int c = 0; c < numChannels; ++c) {
            const float* src = outPtrs_[static_cast<size_t>(std::min(c, outputs_ - 1))];
            if (inputs_ == 0) {
                for (int s = 0; s < n; ++s) audio[c][s] += src[s];
            } else {
                std::memcpy(audio[c], src, sizeof(float) * static_cast<size_t>(n));
            }
        }
    }

    void reset() override { dsp_->instanceClear(); }
    const char* name() const override { return name_.c_str(); }

private:
    interpreter_dsp_factory* factory_;
    interpreter_dsp* dsp_;
    std::string name_;
    int inputs_ = 0, outputs_ = 0;
    double sampleRate_ = 0.0;
    int maxBlock_ = 0;
    std::vector<std::vector<float>> inBufs_, outBufs_;
    std::vector<float*> inPtrs_, outPtrs_;
};

}  // namespace

void setFaustLibrariesPath(const std::string& path) {
    std::lock_guard<std::mutex> lock(faustMutex());
    librariesPath() = path;
}

FaustCompileResult compileFaust(const std::string& code, const std::string& name, double sampleRate) {
    FaustCompileResult r;
    const auto t0 = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(faustMutex());
    const std::string lib = librariesPath();
    const char* argv[] = {"-I", lib.c_str()};
    std::string error;
    interpreter_dsp_factory* factory = createInterpreterDSPFactoryFromString(name, code, 2, argv, error);
    if (!factory) {
        r.error = error.empty() ? "Faust compile failed" : error;
        return r;
    }
    interpreter_dsp* dsp = factory->createDSPInstance();
    if (!dsp) {
        deleteInterpreterDSPFactory(factory);
        r.error = "could not create a Faust DSP instance";
        return r;
    }
    dsp->init(static_cast<int>(sampleRate));
    r.processor = std::make_unique<FaustModule>(factory, dsp, name);
    r.compileSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return r;
}

}  // namespace mainspring
