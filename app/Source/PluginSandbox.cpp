// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginSandbox.h"

#include <nlohmann/json.hpp>

#include "HostedPlugin.h"

#if !JUCE_WINDOWS
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cmath>
#include <chrono>
#include <cstring>
#include <thread>

extern char** environ;
#endif

namespace signalbox::app {

using json = nlohmann::json;

namespace sandbox {

constexpr uint32_t kMagic = 0x53425831;  // "SBX1"
constexpr int kMaxChannels = 8;
constexpr int kMaxBlock = 4096;
constexpr int kMaxMidi = 2048;
constexpr int kMaxParams = 512;
constexpr size_t kControlBytes = size_t{64} << 20;  // plugin state can be large; the mapping is sparse

// Helper side file descriptors, set up by posix_spawn.
constexpr int kFdAudioReq = 3, kFdAudioResp = 4, kFdCtlReq = 5, kFdCtlResp = 6, kFdShared = 7;

enum Op : int32_t { Load = 1, Prepare, SaveState, LoadState, ShowEditor, Quit };

struct Midi {
    int32_t offset;
    uint8_t status, data1, data2, pad;
};

struct Time {
    double sampleRate, bpm, quarter, barStart, loopStart, loopEnd;
    int64_t sample;
    int32_t numerator, denominator, playing, pad;
};

struct Shared {
    uint32_t magic;
    // One block, written by the host before each request.
    int32_t frames, channels, numMidi, numParams, reset;
    Time time;
    Midi midi[kMaxMidi];
    struct {
        int32_t index;
        float value;
    } params[kMaxParams];
    float audio[kMaxChannels][kMaxBlock];
    // Written by the helper after each block.
    std::atomic<int32_t> latency;
    // A control request and its answer: text (JSON or a state blob).
    int32_t ctlOp, ctlOk;
    uint64_t ctlLen;
    char ctl[1];  // kControlBytes follow
};

size_t sharedSize() { return offsetof(Shared, ctl) + kControlBytes; }

}  // namespace sandbox

using sandbox::Shared;

#if JUCE_WINDOWS

std::unique_ptr<SandboxedPlugin> SandboxedPlugin::create(const juce::PluginDescription&, double, int,
                                                         std::string& error) {
    error = "Running plugins in their own process is not available on Windows yet";
    return nullptr;
}
SandboxedPlugin::~SandboxedPlugin() = default;
void SandboxedPlugin::prepare(double, int) {}
void SandboxedPlugin::process(float* const*, int, int, std::span<const MidiEvent>, const TimeInfo&) {}
void SandboxedPlugin::reset() {}
void SandboxedPlugin::setParameter(int, float) {}
int SandboxedPlugin::latencySamples() const { return 0; }
std::string SandboxedPlugin::saveState() const { return {}; }
void SandboxedPlugin::loadState(const std::string&) {}
bool SandboxedPlugin::showEditor(const juce::String&) { return false; }
std::unique_ptr<PluginSandboxHelper> startPluginSandbox(const juce::StringArray&) { return nullptr; }

#else

namespace {

bool writeByte(int fd) {
    const char c = 1;
    for (;;) {
        const ssize_t n = ::write(fd, &c, 1);
        if (n == 1) return true;
        if (n < 0 && errno == EINTR) continue;
        return false;
    }
}

// 1: a byte arrived. 0: timed out. -1: the other side is gone.
int waitByte(int fd, int timeoutMs) {
    pollfd p{fd, POLLIN, 0};
    for (;;) {
        const int r = ::poll(&p, 1, timeoutMs);
        if (r < 0 && errno == EINTR) continue;
        if (r == 0) return 0;
        if (r < 0) return -1;
        char c;
        const ssize_t n = ::read(fd, &c, 1);
        if (n == 1) return 1;
        if (n < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        return -1;  // EOF or error
    }
}

void setFlags(int fd, bool nonBlocking) {
    ::fcntl(fd, F_SETFD, FD_CLOEXEC);
    if (nonBlocking) ::fcntl(fd, F_SETFL, ::fcntl(fd, F_GETFL) | O_NONBLOCK);
}

}  // namespace

// ------------------------------------------------------------------ host side

std::unique_ptr<SandboxedPlugin> SandboxedPlugin::create(const juce::PluginDescription& description,
                                                         double sampleRate, int maxBlock, std::string& error) {
    std::unique_ptr<SandboxedPlugin> p(new SandboxedPlugin());
    p->sampleRate_ = sampleRate;
    if (!p->start(error)) return nullptr;
    json req;
    req["description"] = description.createXml()->toString().toStdString();
    req["sampleRate"] = sampleRate;
    req["maxBlock"] = std::min(maxBlock, sandbox::kMaxBlock);
    std::string reply;
    if (!p->control(sandbox::Load, req.dump(), reply, 60000)) {
        error = description.name.toStdString() + " crashed or stopped answering while loading in its own process";
        return nullptr;
    }
    json info = json::parse(reply, nullptr, false);
    if (info.is_discarded() || !info.value("error", std::string()).empty()) {
        error = info.is_discarded() ? "the plugin helper answered nonsense" : info["error"].get<std::string>();
        return nullptr;
    }
    p->name_ = info.value("name", description.name.toStdString());
    p->instrument_ = info.value("instrument", false);
    for (const auto& q : info.value("params", json::array()))
        p->params_.push_back({q.value("id", ""), q.value("name", ""), 0.0f, 1.0f, q.value("default", 0.0f)});
    p->pending_.reserve(sandbox::kMaxParams);
    return p;
}

bool SandboxedPlugin::start(std::string& error) {
    // Shared memory: created, mapped and unlinked at once; the helper gets the
    // descriptor, so no name is left behind even if both sides crash.
    char name[64];
    static std::atomic<int> counter{0};
    std::snprintf(name, sizeof name, "/sbx-%d-%d", static_cast<int>(::getpid()), counter.fetch_add(1));
    const int shm = ::shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (shm < 0) {
        error = std::string("could not create shared memory: ") + std::strerror(errno);
        return false;
    }
    ::shm_unlink(name);
    sharedBytes_ = sandbox::sharedSize();
    if (::ftruncate(shm, static_cast<off_t>(sharedBytes_)) != 0) {
        error = std::string("could not size shared memory: ") + std::strerror(errno);
        ::close(shm);
        return false;
    }
    void* mem = ::mmap(nullptr, sharedBytes_, PROT_READ | PROT_WRITE, MAP_SHARED, shm, 0);
    if (mem == MAP_FAILED) {
        error = std::string("could not map shared memory: ") + std::strerror(errno);
        ::close(shm);
        return false;
    }
    shared_ = static_cast<Shared*>(mem);
    shared_->magic = sandbox::kMagic;

    int a[2], b[2], c[2], d[2];  // audio req, audio resp, ctl req, ctl resp
    if (::pipe(a) || ::pipe(b) || ::pipe(c) || ::pipe(d)) {
        error = "could not create pipes";
        ::close(shm);
        return false;
    }
    // Move the helper's ends out of the way of 3..7 before dup2 puts them there.
    int theirs[5] = {a[0], b[1], c[0], d[1], shm};
    for (int& fd : theirs) {
        const int high = ::fcntl(fd, F_DUPFD_CLOEXEC, 64);
        ::close(fd);
        fd = high;
    }
    audioReq_ = a[1];
    audioResp_ = b[0];
    ctlReq_ = c[1];
    ctlResp_ = d[0];
    for (int fd : {audioReq_, ctlReq_, ctlResp_}) setFlags(fd, false);
    setFlags(audioResp_, true);
    ::signal(SIGPIPE, SIG_IGN);  // a dead helper must not kill us on write

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    const int targets[5] = {sandbox::kFdAudioReq, sandbox::kFdAudioResp, sandbox::kFdCtlReq, sandbox::kFdCtlResp,
                            sandbox::kFdShared};
    for (int i = 0; i < 5; ++i) posix_spawn_file_actions_adddup2(&actions, theirs[i], targets[i]);
    const auto exe = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName().toStdString();
    std::vector<std::string> argStore = {exe, "--plugin-sandbox"};
    std::vector<char*> argv;
    for (auto& s : argStore) argv.push_back(s.data());
    argv.push_back(nullptr);
    pid_t pid = -1;
    const int rc = ::posix_spawn(&pid, exe.c_str(), &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    for (int fd : theirs) ::close(fd);
    if (rc != 0) {
        error = std::string("could not start the plugin helper: ") + std::strerror(rc);
        return false;
    }
    pid_ = pid;
    return true;
}

SandboxedPlugin::~SandboxedPlugin() {
    if (pid_ > 0 && !dead_.load()) {
        std::string ignored;
        control(sandbox::Quit, "{}", ignored, 500);
    }
    for (int fd : {audioReq_, audioResp_, ctlReq_, ctlResp_})
        if (fd >= 0) ::close(fd);
    if (shared_) ::munmap(shared_, sharedBytes_);
    if (pid_ > 0) {
        // The helper sees its pipes close and quits; reap it without waiting here.
        std::thread([pid = pid_] {
            for (int i = 0; i < 40; ++i) {
                if (::waitpid(pid, nullptr, WNOHANG) == pid) return;
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            ::kill(pid, SIGKILL);
            ::waitpid(pid, nullptr, 0);
        }).detach();
    }
}

bool SandboxedPlugin::control(int op, const std::string& request, std::string& reply, int timeoutMs) const {
    std::lock_guard lock(ctlMutex_);
    if (dead_.load() || request.size() > sandbox::kControlBytes) return false;
    std::memcpy(shared_->ctl, request.data(), request.size());
    shared_->ctlLen = request.size();
    shared_->ctlOp = op;
    shared_->ctlOk = 0;
    if (!writeByte(ctlReq_) || waitByte(ctlResp_, timeoutMs) != 1) {
        const_cast<std::atomic<bool>&>(dead_).store(true);
        return false;
    }
    reply.assign(shared_->ctl, std::min<uint64_t>(shared_->ctlLen, sandbox::kControlBytes));
    return shared_->ctlOk != 0;
}

void SandboxedPlugin::prepare(double sampleRate, int maxBlockSize) {
    sampleRate_ = sampleRate;
    std::string reply;
    control(sandbox::Prepare,
            json{{"sampleRate", sampleRate}, {"maxBlock", std::min(maxBlockSize, sandbox::kMaxBlock)}}.dump(), reply,
            10000);
}

void SandboxedPlugin::reset() { resetRequested_ = true; }

void SandboxedPlugin::setParameter(int index, float value) {
    for (auto& p : pending_)
        if (p.index == index) {
            p.value = value;
            return;
        }
    if (pending_.size() < static_cast<size_t>(sandbox::kMaxParams)) pending_.push_back({index, value});
}

int SandboxedPlugin::latencySamples() const {
    return shared_ ? shared_->latency.load(std::memory_order_relaxed) : 0;
}

void SandboxedPlugin::bypass(float* const* audio, int numChannels, int numFrames) const {
    (void)audio;
    (void)numChannels;
    (void)numFrames;
    // An instrument adds nothing; an effect leaves the audio as it was.
}

void SandboxedPlugin::process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                              const TimeInfo& time) {
    if (dead_.load(std::memory_order_relaxed)) return bypass(audio, numChannels, numFrames);
    if (inFlight_) {
        // The last block's answer came late. Until it arrives the helper still
        // owns the shared block, so this one is skipped too.
        const int r = waitByte(audioResp_, 0);
        if (r < 0) dead_.store(true);
        if (r != 1) {
            late_.fetch_add(1, std::memory_order_relaxed);
            return bypass(audio, numChannels, numFrames);
        }
        inFlight_ = false;
    }
    const int channels = std::min(numChannels, sandbox::kMaxChannels);
    for (int start = 0; start < numFrames; start += sandbox::kMaxBlock) {
        const int n = std::min(sandbox::kMaxBlock, numFrames - start);
        Shared& s = *shared_;
        s.frames = n;
        s.channels = channels;
        for (int c = 0; c < channels; ++c) {
            if (instrument_)
                std::fill(s.audio[c], s.audio[c] + n, 0.0f);
            else
                std::memcpy(s.audio[c], audio[c] + start, static_cast<size_t>(n) * sizeof(float));
        }
        int m = 0;
        for (const auto& e : midi) {
            if (e.offset < start || e.offset >= start + n || m >= sandbox::kMaxMidi) continue;
            s.midi[m++] = {e.offset - start, e.status, e.data1, e.data2, 0};
        }
        s.numMidi = m;
        s.numParams = static_cast<int32_t>(pending_.size());
        for (size_t i = 0; i < pending_.size(); ++i) s.params[i] = {pending_[i].index, pending_[i].value};
        pending_.clear();
        s.reset = resetRequested_ ? 1 : 0;
        resetRequested_ = false;
        const double secondsIn = static_cast<double>(start) / time.sampleRate;
        s.time = {time.sampleRate,
                  time.bpm,
                  time.quarterPosition + secondsIn * time.bpm / 60.0,
                  time.barStartQuarter,
                  time.loopStartQuarter,
                  time.loopEndQuarter,
                  time.timelineSample + start,
                  time.meter.numerator,
                  time.meter.denominator,
                  time.playing ? 1 : 0,
                  0};

        if (!writeByte(audioReq_)) {
            dead_.store(true);
            return bypass(audio, numChannels, numFrames);
        }
        // Most of one block's time: longer would make every other track late too.
        // Offline (export) there is no deadline beyond noticing a hung helper.
        const int deadlineMs = time.offline ? 30000 : std::max(2, static_cast<int>(std::ceil(800.0 * n / time.sampleRate)));
        const int r = waitByte(audioResp_, deadlineMs);
        if (r != 1) {
            if (r < 0 || time.offline) dead_.store(true);  // offline, a 30 s silence means it hung
            else {
                inFlight_ = true;
                late_.fetch_add(1, std::memory_order_relaxed);
            }
            return bypass(audio, numChannels, numFrames);
        }
        for (int c = 0; c < numChannels; ++c) {
            const float* src = s.audio[std::min(c, channels - 1)];
            float* dst = audio[c] + start;
            if (instrument_)
                for (int i = 0; i < n; ++i) dst[i] += src[i];
            else
                std::memcpy(dst, src, static_cast<size_t>(n) * sizeof(float));
        }
    }
}

std::string SandboxedPlugin::saveState() const {
    std::string reply;
    return control(sandbox::SaveState, "", reply, 10000) ? reply : std::string();
}

void SandboxedPlugin::loadState(const std::string& state) {
    std::string reply;
    control(sandbox::LoadState, state, reply, 10000);
}

bool SandboxedPlugin::showEditor(const juce::String& title) {
    std::string reply;
    return control(sandbox::ShowEditor, json{{"title", title.toStdString()}}.dump(), reply, 10000);
}

// ------------------------------------------------------------------ helper side

namespace {

class EditorWindow final : public juce::DocumentWindow {
public:
    explicit EditorWindow(const juce::String& title)
        : DocumentWindow(title, juce::Colours::black, DocumentWindow::closeButton) {
        setUsingNativeTitleBar(true);
    }
    void closeButtonPressed() override { setVisible(false); }
};

class Helper final : public PluginSandboxHelper, private juce::Thread {
public:
    Helper() : juce::Thread("plugin sandbox audio") {
        void* mem = ::mmap(nullptr, sandbox::sharedSize(), PROT_READ | PROT_WRITE, MAP_SHARED, sandbox::kFdShared, 0);
        if (mem == MAP_FAILED || static_cast<Shared*>(mem)->magic != sandbox::kMagic) {
            std::fprintf(stderr, "plugin sandbox: no shared memory from the host\n");
            std::_Exit(2);
        }
        shared_ = static_cast<Shared*>(mem);
        juce::addDefaultFormatsToManager(formats_);
        control_ = std::thread([this] { controlLoop(); });
    }

    ~Helper() override {
        stopThread(2000);
        if (control_.joinable()) control_.detach();  // blocked in read(); the process is ending
        editor_.reset();
        plugin_.reset();
    }

private:
    // Control requests: read on this thread, run on the message thread.
    void controlLoop() {
        for (;;) {
            if (waitByte(sandbox::kFdCtlReq, -1) != 1) break;
            bool quit = false;
            juce::MessageManager::getInstance()->callFunctionOnMessageThread(
                [](void* self) -> void* {
                    static_cast<Helper*>(self)->handleControl();
                    return nullptr;
                },
                this);
            quit = shared_->ctlOp == sandbox::Quit;
            if (!writeByte(sandbox::kFdCtlResp) || quit) break;
        }
        finish();
    }

    void reply(bool ok, const std::string& text) {
        const size_t n = std::min(text.size(), sandbox::kControlBytes);
        std::memcpy(shared_->ctl, text.data(), n);
        shared_->ctlLen = n;
        shared_->ctlOk = ok ? 1 : 0;
    }

    void handleControl() {
        const std::string request(shared_->ctl, std::min<uint64_t>(shared_->ctlLen, sandbox::kControlBytes));
        switch (shared_->ctlOp) {
            case sandbox::Load: return load(json::parse(request, nullptr, false));
            case sandbox::Prepare: {
                const json p = json::parse(request, nullptr, false);
                if (plugin_ && !p.is_discarded()) {
                    stopAudio();
                    plugin_->prepare(p.value("sampleRate", 48000.0), p.value("maxBlock", 512));
                    startAudio();
                }
                return reply(plugin_ != nullptr, "{}");
            }
            case sandbox::SaveState: return reply(plugin_ != nullptr, plugin_ ? plugin_->saveState() : std::string());
            case sandbox::LoadState:
                if (plugin_) plugin_->loadState(request);
                return reply(plugin_ != nullptr, "{}");
            case sandbox::ShowEditor: return showEditor(json::parse(request, nullptr, false));
            case sandbox::Quit: return reply(true, "{}");
            default: return reply(false, "{}");
        }
    }

    void load(const json& req) {
        json out = json::object();
        std::unique_ptr<juce::XmlElement> xml;
        if (!req.is_discarded()) xml = juce::parseXML(juce::String(req.value("description", std::string())));
        juce::PluginDescription desc;
        if (!xml || !desc.loadFromXml(*xml)) {
            out["error"] = "the plugin helper got no usable plugin description";
            return reply(false, out.dump());
        }
        const double rate = req.value("sampleRate", 48000.0);
        const int block = req.value("maxBlock", 512);
        juce::String err;
        auto instance = formats_.createPluginInstance(desc, rate, block, err);
        if (!instance) {
            out["error"] = ("could not load " + desc.name + ": " + err).toStdString();
            return reply(false, out.dump());
        }
        plugin_ = std::make_unique<HostedPlugin>(std::move(instance));
        plugin_->prepare(rate, block);
        out["name"] = plugin_->name();
        out["instrument"] = plugin_->isInstrument();
        out["params"] = json::array();
        for (const auto& p : plugin_->parameters())
            out["params"].push_back({{"id", p.id}, {"name", p.name}, {"default", p.defaultValue}});
        shared_->latency.store(plugin_->latencySamples());
        startAudio();
        reply(true, out.dump());
    }

    void showEditor(const json& req) {
        if (!plugin_) return reply(false, "{}");
        if (!editor_) {
            editor_ = std::make_unique<EditorWindow>(
                juce::String(req.is_discarded() ? std::string(plugin_->name()) : req.value("title", std::string())));
            auto* ed = plugin_->instance().createEditorAndMakeActive();
            if (!ed) ed = new juce::GenericAudioProcessorEditor(plugin_->instance());
            editor_->setContentOwned(ed, true);
            editor_->centreWithSize(ed->getWidth(), ed->getHeight());
        }
        editor_->setVisible(true);
        editor_->toFront(true);
        reply(true, "{}");
    }

    void startAudio() {
        if (!isThreadRunning()) startThread(juce::Thread::Priority::highest);
    }
    void stopAudio() {
        // The audio thread waits in poll() with a short timeout, so it notices.
        stopThread(2000);
    }

    void run() override {
        std::vector<MidiEvent> midi;
        midi.reserve(sandbox::kMaxMidi);
        while (!threadShouldExit()) {
            const int r = waitByte(sandbox::kFdAudioReq, 100);
            if (r == 0) continue;
            if (r < 0) break;  // the host is gone
            Shared& s = *shared_;
            if (s.reset) plugin_->reset();
            for (int i = 0; i < s.numParams; ++i) plugin_->setParameter(s.params[i].index, s.params[i].value);
            midi.clear();
            for (int i = 0; i < s.numMidi; ++i)
                midi.push_back({s.midi[i].offset, s.midi[i].status, s.midi[i].data1, s.midi[i].data2});
            TimeInfo t;
            t.sampleRate = s.time.sampleRate;
            t.bpm = s.time.bpm;
            t.quarterPosition = s.time.quarter;
            t.barStartQuarter = s.time.barStart;
            t.loopStartQuarter = s.time.loopStart;
            t.loopEndQuarter = s.time.loopEnd;
            t.timelineSample = s.time.sample;
            t.meter = {s.time.numerator, s.time.denominator};
            t.playing = s.time.playing != 0;
            float* ptrs[sandbox::kMaxChannels];
            for (int c = 0; c < s.channels; ++c) ptrs[c] = s.audio[c];
            plugin_->process(ptrs, s.channels, s.frames, midi, t);
            s.latency.store(plugin_->latencySamples(), std::memory_order_relaxed);
            if (!writeByte(sandbox::kFdAudioResp)) break;
        }
        if (!threadShouldExit()) finish();
    }

    void finish() {
        if (finishing_.exchange(true)) return;
        juce::MessageManager::callAsync([] { juce::JUCEApplicationBase::quit(); });
    }

    Shared* shared_ = nullptr;
    juce::AudioPluginFormatManager formats_;
    std::unique_ptr<HostedPlugin> plugin_;
    std::unique_ptr<EditorWindow> editor_;
    std::thread control_;
    std::atomic<bool> finishing_{false};
};

}  // namespace

std::unique_ptr<PluginSandboxHelper> startPluginSandbox(const juce::StringArray&) {
#if JUCE_MAC
    juce::Process::setDockIconVisible(false);
#endif
    return std::make_unique<Helper>();
}

#endif

}  // namespace signalbox::app
