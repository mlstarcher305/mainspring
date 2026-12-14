// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "signalbox/Wav.h"

namespace signalbox {

// What Signalbox works out about a sample by listening to it and reading its
// name. Pure data: analyseSample() fills it and the tests check it.
struct SampleAnalysis {
    double seconds = 0.0;
    double sampleRate = 0.0;
    int channels = 0;
    float peak = 0.0f;      // highest absolute sample, 0..1 for normal audio
    float loudness = 0.0f;  // RMS over the loudest 400 ms, 0..1
    double bpm = 0.0;       // 0 when it has no tempo (one-shots, or unsure)
    std::string bpmFrom;    // "name", "audio" or ""
    std::string key;        // "C", "F#m", ...; "" when unknown
    std::string keyFrom;    // "name", "audio" or ""
    std::string type;       // "loop" or "one-shot"
    std::string category;   // "kick", "snare", "bass", ... or ""
    std::vector<uint8_t> overview;  // kOverviewPoints peaks, 0..255
    int onsets = 0;

    static constexpr int kOverviewPoints = 96;
};

// Reads tempo, key and category from a file name and the folders above it
// ("Drums/Kicks/Kick 808 Long.wav", "Cmin_124bpm_bass loop.aif").
struct NameHints {
    double bpm = 0.0;
    std::string key;
    std::string type;  // "loop", "one-shot" or ""
    std::string category;
};
NameHints readNameHints(const std::string& fileName, const std::string& folders = {});

// Listens to `audio` (only its first `maxSeconds`) and combines that with the
// name hints. Deterministic.
SampleAnalysis analyseSample(const AudioData& audio, const std::string& fileName, const std::string& folders = {},
                             double maxSeconds = 45.0);

// Tempo of a loop from its onsets and length; 0 when there is no clear beat.
double detectLoopBpm(const AudioData& audio, double maxSeconds = 45.0);
// Key from pitch content ("Am", "Eb", ...), "" when unclear.
std::string detectKey(const AudioData& audio, double maxSeconds = 45.0);
// "C#m" style key from loose spellings ("c# minor", "Dbmaj", "a min"); "" if not a key.
std::string normaliseKey(const std::string& text);

// One sample in the library: what analysis found, overlaid with what the user
// set (favorite, tags, collections, and corrections of tempo, key, type and
// category).
struct SampleInfo {
    std::string path;      // absolute
    std::string name;      // file name without extension
    std::string format;    // "wav", "aiff", "flac", ...
    std::string root;      // the library folder it was found under
    std::string folder;    // folders between root and file, "/"-separated
    int64_t bytes = 0;
    int64_t modified = 0;  // seconds since the epoch
    SampleAnalysis analysis;
    std::string error;     // why it could not be read; analysis is empty then
    std::string pack;      // the sample pack it came in ("…/packs/<pack>/…", the layout Splice uses); "" if none

    // In a store somewhere else and not on this disk yet: the file at `path`
    // does not exist. `provider` names who can fetch it (an extension's id).
    bool remote = false;
    std::string provider;
    bool fetching = false;  // a fetch was asked for and has not come back

    // The user's.
    bool favorite = false;
    std::vector<std::string> tags;
    std::vector<std::string> collections;
    int64_t lastUsed = 0;  // seconds since the epoch; 0 = never
    int uses = 0;
    std::optional<double> bpmSet;
    std::optional<std::string> keySet, typeSet, categorySet;

    // Analysis overlaid with the user's corrections.
    double bpm() const { return bpmSet ? *bpmSet : analysis.bpm; }
    std::string key() const { return keySet ? *keySet : analysis.key; }
    std::string type() const { return typeSet ? *typeSet : analysis.type; }
    std::string category() const { return categorySet ? *categorySet : analysis.category; }
};

struct SampleQuery {
    std::string text;      // words, all of which must match name, folders, category, tags or key
    std::string type;      // "loop", "one-shot" or "" for both
    std::string category;  // "" for any
    double bpmMin = 0.0, bpmMax = 0.0;  // 0 = no limit; with a range, samples without a tempo are left out
    std::string key;       // "Am"; also matches samples in the relative key when keyRelative
    bool keyRelative = false;
    bool favorites = false;
    std::string tag;
    std::string collection;
    std::string root;      // only under this library folder
    std::string where;     // "here": files on this disk; "away": not downloaded yet; "" for both
    double maxSeconds = 0.0;
    std::string sort = "name";  // name, bpm, key, length, recent (last used), added (newest file)
    size_t offset = 0;
    size_t limit = 100;
};

struct SampleSearchResult {
    size_t total = 0;
    std::vector<SampleInfo> samples;
};

struct SampleScanStatus {
    bool scanning = false;
    std::string folder;    // being scanned now
    int64_t seen = 0;      // files looked at in this scan
    int64_t analysed = 0;  // of which new or changed, so analysed
    int64_t samples = 0;   // in the library now
};

// A place sample apps are known to keep their downloads, offered as a library
// folder when it exists ("splice": ~/Splice/sounds and its relatives).
struct SampleSource {
    std::string id;    // "splice", "splice-ableton"
    std::string name;  // "Splice", for people
    std::string path;
    bool exists = false;
};
// Every known place under `home`, found or not.
std::vector<SampleSource> knownSampleSources(const std::string& home);
// The pack a file belongs to, from its folders: the folder after one named
// "packs" ("Splice/sounds/packs/Lo-Fi Keys/loops" -> "Lo-Fi Keys"). "" if none.
std::string samplePackOf(const std::string& folders);

// The user's sample library: folders they add, indexed in the background, with
// metadata, tags and favorites kept in a data folder (~/.signalbox/samples):
// index.json holds what analysis found (can be rebuilt), user.json the user's
// folders, tags, favorites, collections and corrections (can't be).
// Thread-safe: scans run on a thread of their own.
class SampleLibrary {
public:
    // Reads a file Signalbox can't read itself (anything but WAV). The front
    // end sets one (the app: JUCE's readers for AIFF, FLAC, Ogg, MP3).
    using Decoder = std::function<bool(const std::string& path, double maxSeconds, AudioData& out, std::string& error)>;

    // `dataDir` empty: nothing is saved (tests).
    explicit SampleLibrary(std::string dataDir);
    ~SampleLibrary();
    SampleLibrary(const SampleLibrary&) = delete;
    SampleLibrary& operator=(const SampleLibrary&) = delete;

    void setDecoder(Decoder d);
    // Reads a sample with the decoder or the built-in WAV reader.
    bool read(const std::string& path, AudioData& out, std::string& error, double maxSeconds = 0.0) const;
    static bool isSampleFile(const std::string& path);

    // ---- library folders
    std::vector<std::string> roots() const;
    // Adds a folder (and scans it). False when it is not a folder.
    bool addRoot(const std::string& folder, std::string& error);
    bool removeRoot(const std::string& folder);

    // ---- scanning: new and changed files are analysed, gone ones forgotten.
    // `folder` empty: every library folder. Returns at once.
    void scan(const std::string& folder = {});
    // Blocks until the current scan is done (tests and tools).
    void waitForScan();
    SampleScanStatus status() const;

    // ---- reading
    SampleSearchResult search(const SampleQuery& q) const;
    std::optional<SampleInfo> get(const std::string& path) const;
    // Samples named `fileName` (any folder), best match first: same size,
    // then newest. For relinking missing files.
    std::vector<std::string> findByName(const std::string& fileName, int64_t bytes = -1) const;
    struct Facet {
        std::string name;
        int count = 0;
    };
    struct Facets {
        std::vector<Facet> categories, tags, collections, keys;
        int loops = 0, oneShots = 0, favorites = 0, total = 0, away = 0;
    };
    Facets facets() const;

    // ---- the user's changes; a sample outside the library folders can be
    // tagged too (it is analysed on the spot). False when the file can't be read.
    struct Change {
        std::optional<bool> favorite;
        std::optional<std::vector<std::string>> tags;
        std::optional<std::vector<std::string>> collections;
        // Set: correction; set to nullopt inside: back to what analysis found.
        std::optional<std::optional<double>> bpm;
        std::optional<std::optional<std::string>> key, type, category;
    };
    std::optional<SampleInfo> update(const std::string& path, const Change& change, std::string& error);
    // Counts a use (dragged in, loaded into a sampler).
    void markUsed(const std::string& path);
    // Renames or removes a collection on every sample.
    int renameCollection(const std::string& from, const std::string& to);

    // ---- samples kept somewhere else (a bucket an extension mirrors the
    // library to). They are listed and searched like any other; the file
    // arrives when someone asks for it.
    // Lists samples that are not on this disk. Each needs an absolute `path`
    // (where the file will be put) and what is known about it in `analysis`.
    // Paths with a file already there, or already in the library from a scan,
    // are left alone. Returns how many are now listed as away.
    int addRemote(const std::string& provider, std::vector<SampleInfo> samples);
    // Forgets away samples of `provider` (`paths` empty: all of them). Files
    // that have arrived are not touched.
    int removeRemote(const std::string& provider, const std::vector<std::string>& paths = {});
    // Marks an away sample as being fetched and says who fetches it. False
    // when `path` is not an away sample.
    bool requestFetch(const std::string& path, std::string& provider);
    // The file at `path` has arrived (or `failure` says why not): analyses it
    // now and makes it an ordinary sample. Also takes in any new file under a
    // library folder without waiting for a scan.
    std::optional<SampleInfo> arrived(const std::string& path, const std::string& failure, std::string& error);

    // ---- noticing new files: every `seconds`, folders whose contents changed
    // are scanned again. 0 turns it off (the default).
    void setWatch(double seconds);

    // Goes up whenever the library changes (scan progress, edits). Hosts poll it.
    uint64_t generation() const { return generation_.load(std::memory_order_acquire); }

private:
    struct UserData {
        bool favorite = false;
        std::vector<std::string> tags, collections;
        int64_t lastUsed = 0;
        int uses = 0;
        std::optional<double> bpm;
        std::optional<std::string> key, type, category;
        bool empty() const;
    };
    SampleInfo withUser(const SampleInfo& s) const;
    void scanThread(std::vector<std::string> folders);
    std::optional<SampleInfo> analyseFile(const std::string& path, const std::string& root) const;
    void loadLocked();
    void saveIndexLocked() const;
    void saveUserLocked() const;
    void bump() { generation_.fetch_add(1, std::memory_order_acq_rel); }
    void stopScan();
    void watchThread();
    std::string folderStamp(const std::string& root) const;

    std::string dataDir_;
    Decoder decoder_;
    mutable std::mutex mutex_;
    std::vector<std::string> roots_;
    std::map<std::string, SampleInfo> index_;      // by path
    std::map<std::string, UserData> user_;          // by path
    SampleScanStatus status_;
    std::atomic<uint64_t> generation_{1};
    std::thread thread_;
    std::atomic<bool> stop_{false};
    std::vector<std::string> pendingScan_;
    bool rescanAll_ = false;
    std::thread watch_;
    std::atomic<bool> stopWatch_{false};
    std::atomic<int> watchMs_{0};
};

}  // namespace signalbox
