// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/SampleLibrary.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

namespace signalbox {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

std::string lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string extensionOf(const std::string& path) {
    auto e = lower(fs::path(path).extension().string());
    if (!e.empty() && e[0] == '.') e.erase(0, 1);
    if (e == "wave") e = "wav";
    if (e == "aif") e = "aiff";
    return e;
}

int64_t nowSeconds() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

int64_t modifiedSeconds(const fs::path& p) {
    std::error_code ec;
    const auto t = fs::last_write_time(p, ec);
    if (ec) return 0;
    // The file clock's own epoch: only compared with itself and used for order.
    return std::chrono::duration_cast<std::chrono::seconds>(t.time_since_epoch()).count();
}

const char* kB64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string toBase64(const std::vector<uint8_t>& in) {
    std::string out;
    for (size_t i = 0; i < in.size(); i += 3) {
        uint32_t v = static_cast<uint32_t>(in[i]) << 16;
        if (i + 1 < in.size()) v |= static_cast<uint32_t>(in[i + 1]) << 8;
        if (i + 2 < in.size()) v |= in[i + 2];
        out += kB64[(v >> 18) & 63];
        out += kB64[(v >> 12) & 63];
        out += i + 1 < in.size() ? kB64[(v >> 6) & 63] : '=';
        out += i + 2 < in.size() ? kB64[v & 63] : '=';
    }
    return out;
}

std::vector<uint8_t> fromBase64(const std::string& in) {
    std::vector<uint8_t> out;
    uint32_t v = 0;
    int bits = 0;
    for (char c : in) {
        const char* p = std::strchr(kB64, c);
        if (c == '=' || !p || c == 0) continue;
        v = (v << 6) | static_cast<uint32_t>(p - kB64);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((v >> bits) & 0xFF));
        }
    }
    return out;
}

bool writeAtomically(const fs::path& file, const std::string& text) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    const fs::path tmp = file.string() + ".tmp";
    {
        std::ofstream f(tmp);
        if (!f) return false;
        f << text;
        if (!f) return false;
    }
    fs::rename(tmp, file, ec);
    return !ec;
}

json readJson(const fs::path& file) {
    std::ifstream f(file);
    if (!f) return json::object();
    try {
        return json::parse(f);
    } catch (const json::exception&) {
        return json::object();
    }
}

std::string relativeMinorOrMajor(const std::string& key) {
    static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (key.empty()) return {};
    const bool minor = key.back() == 'm';
    const std::string note = minor ? key.substr(0, key.size() - 1) : key;
    int pc = -1;
    for (int i = 0; i < 12; ++i)
        if (note == names[i]) pc = i;
    if (pc < 0) return {};
    return minor ? std::string(names[(pc + 3) % 12]) : std::string(names[(pc + 9) % 12]) + "m";
}

// Is `p` the folder `root` or inside it?
bool isUnder(const std::string& p, const std::string& root) {
    if (p == root) return true;
    std::string r = root;
    if (!r.empty() && r.back() != '/' && r.back() != '\\') r += '/';
    return p.compare(0, r.size(), r) == 0;
}

std::vector<std::string> uniqueSorted(std::vector<std::string> v) {
    for (auto& s : v) {
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(0, 1);
    }
    v.erase(std::remove(v.begin(), v.end(), std::string()), v.end());
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end()), v.end());
    return v;
}

}  // namespace

bool SampleLibrary::UserData::empty() const {
    return !favorite && tags.empty() && collections.empty() && lastUsed == 0 && uses == 0 && !bpm && !key && !type &&
           !category;
}

SampleLibrary::SampleLibrary(std::string dataDir) : dataDir_(std::move(dataDir)) {
    std::lock_guard lock(mutex_);
    loadLocked();
}

SampleLibrary::~SampleLibrary() {
    setWatch(0.0);
    stopScan();
}

void SampleLibrary::stopScan() {
    stop_ = true;
    if (thread_.joinable()) thread_.join();
    stop_ = false;
}

void SampleLibrary::setDecoder(Decoder d) {
    std::lock_guard lock(mutex_);
    decoder_ = std::move(d);
}

bool SampleLibrary::isSampleFile(const std::string& path) {
    static const std::set<std::string> exts = {"wav", "aiff", "flac", "ogg", "mp3"};
    const auto name = fs::path(path).filename().string();
    return !name.empty() && name[0] != '.' && exts.count(extensionOf(path)) > 0;
}

bool SampleLibrary::read(const std::string& path, AudioData& out, std::string& error, double maxSeconds) const {
    Decoder decoder;
    {
        std::lock_guard lock(mutex_);
        decoder = decoder_;
    }
    if (extensionOf(path) == "wav") {
        if (readWav(path, out, error)) return true;
        if (!decoder) return false;
    }
    if (!decoder) {
        error = "can't read ." + extensionOf(path) + " files here";
        return false;
    }
    error.clear();
    return decoder(path, maxSeconds, out, error);
}

std::vector<std::string> SampleLibrary::roots() const {
    std::lock_guard lock(mutex_);
    return roots_;
}

bool SampleLibrary::addRoot(const std::string& folder, std::string& error) {
    std::error_code ec;
    const auto abs = fs::weakly_canonical(fs::absolute(folder), ec).string();
    if (ec || !fs::is_directory(abs, ec)) {
        error = "not a folder: " + folder;
        return false;
    }
    {
        std::lock_guard lock(mutex_);
        for (const auto& r : roots_) {
            if (isUnder(abs, r)) {
                error = "already in the library, inside " + r;
                return false;
            }
        }
        // A parent of folders already in the library takes their place.
        std::vector<std::string> kept;
        for (const auto& r : roots_)
            if (!isUnder(r, abs)) kept.push_back(r);
        kept.push_back(abs);
        std::sort(kept.begin(), kept.end());
        roots_ = kept;
        for (auto& [path, s] : index_)
            if (isUnder(path, abs)) s.root = abs;
        saveUserLocked();
    }
    bump();
    scan(abs);
    return true;
}

bool SampleLibrary::removeRoot(const std::string& folder) {
    std::error_code ec;
    const auto abs = fs::weakly_canonical(fs::absolute(folder), ec).string();
    std::lock_guard lock(mutex_);
    auto it = std::find(roots_.begin(), roots_.end(), abs);
    if (it == roots_.end()) it = std::find(roots_.begin(), roots_.end(), folder);
    if (it == roots_.end()) return false;
    const std::string root = *it;
    roots_.erase(it);
    pendingScan_.erase(std::remove(pendingScan_.begin(), pendingScan_.end(), root), pendingScan_.end());
    // Forget what was found there; tags and favorites stay in user.json, so
    // adding the folder back brings them back.
    for (auto i = index_.begin(); i != index_.end();)
        i = i->second.root == root ? index_.erase(i) : std::next(i);
    status_.samples = static_cast<int64_t>(index_.size());
    saveUserLocked();
    saveIndexLocked();
    bump();
    return true;
}

void SampleLibrary::scan(const std::string& folder) {
    std::lock_guard lock(mutex_);
    std::vector<std::string> folders;
    if (folder.empty()) folders = roots_;
    else folders.push_back(folder);
    for (const auto& f : folders)
        if (std::find(pendingScan_.begin(), pendingScan_.end(), f) == pendingScan_.end()) pendingScan_.push_back(f);
    bump();  // listeners hear about every request, even one with nothing to do
    if (status_.scanning || pendingScan_.empty()) return;
    status_.scanning = true;
    status_.seen = status_.analysed = 0;
    if (thread_.joinable()) thread_.join();  // the last scan has finished
    thread_ = std::thread([this] { scanThread({}); });
    bump();
}

void SampleLibrary::waitForScan() {
    for (;;) {
        {
            std::lock_guard lock(mutex_);
            if (!status_.scanning) return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

SampleScanStatus SampleLibrary::status() const {
    std::lock_guard lock(mutex_);
    auto s = status_;
    s.samples = static_cast<int64_t>(index_.size());
    return s;
}

std::optional<SampleInfo> SampleLibrary::analyseFile(const std::string& path, const std::string& root) const {
    SampleInfo s;
    std::error_code ec;
    s.path = path;
    s.name = fs::path(path).stem().string();
    s.format = extensionOf(path);
    s.root = root;
    if (!root.empty()) {
        auto rel = fs::path(path).parent_path().lexically_relative(root).generic_string();
        s.folder = rel == "." ? std::string() : rel;
    } else {
        s.folder = fs::path(path).parent_path().filename().string();
    }
    s.pack = samplePackOf(fs::path(path).parent_path().generic_string());
    s.bytes = static_cast<int64_t>(fs::file_size(path, ec));
    if (ec) return std::nullopt;
    s.modified = modifiedSeconds(path);
    if (s.bytes > (int64_t{400} << 20)) {
        s.error = "too large to analyse";
        const auto hints = readNameHints(s.name, s.folder);
        s.analysis.bpm = hints.bpm;
        s.analysis.bpmFrom = hints.bpm > 0 ? "name" : "";
        s.analysis.key = hints.key;
        s.analysis.keyFrom = hints.key.empty() ? "" : "name";
        s.analysis.type = hints.type.empty() ? "loop" : hints.type;
        s.analysis.category = hints.category;
        return s;
    }
    AudioData audio;
    std::string error;
    if (!read(path, audio, error)) {
        s.error = error.empty() ? "can't read this file" : error;
        return s;
    }
    s.analysis = analyseSample(audio, s.name, s.folder);
    return s;
}

void SampleLibrary::scanThread(std::vector<std::string>) {
    for (;;) {
        std::string root;
        {
            std::lock_guard lock(mutex_);
            if (pendingScan_.empty() || stop_) {
                status_.scanning = false;
                status_.folder.clear();
                pendingScan_.clear();
                saveIndexLocked();
                bump();
                return;
            }
            root = pendingScan_.front();
            pendingScan_.erase(pendingScan_.begin());
            status_.folder = root;
        }
        bump();
        std::set<std::string> seen;
        std::error_code ec;
        auto lastBump = std::chrono::steady_clock::now();
        int sinceSave = 0;
        bool complete = true;
        fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
        for (; !ec && it != end; it.increment(ec)) {
            if (stop_) {
                complete = false;
                break;
            }
            {
                // Removed while scanning: stop here.
                std::lock_guard lock(mutex_);
                if (std::find(roots_.begin(), roots_.end(), root) == roots_.end()) {
                    complete = false;
                    break;
                }
            }
            const auto& entry = *it;
            const auto name = entry.path().filename().string();
            if (!name.empty() && name[0] == '.') {
                if (entry.is_directory(ec)) it.disable_recursion_pending();
                continue;
            }
            if (!entry.is_regular_file(ec) || !isSampleFile(entry.path().string())) continue;
            const auto path = entry.path().string();
            seen.insert(path);
            const auto bytes = static_cast<int64_t>(entry.file_size(ec));
            const auto modified = modifiedSeconds(entry.path());
            bool known = false;
            {
                std::lock_guard lock(mutex_);
                ++status_.seen;
                auto f = index_.find(path);
                known = f != index_.end() && !f->second.remote && f->second.bytes == bytes &&
                        f->second.modified == modified;
                if (known) f->second.root = root;
            }
            if (!known) {
                auto info = analyseFile(path, root);
                std::lock_guard lock(mutex_);
                if (info) index_[path] = std::move(*info);
                ++status_.analysed;
                if (++sinceSave >= 250) {
                    saveIndexLocked();
                    sinceSave = 0;
                }
            }
            const auto now = std::chrono::steady_clock::now();
            if (now - lastBump > std::chrono::milliseconds(250)) {
                lastBump = now;
                bump();
            }
        }
        if (ec) complete = false;
        if (complete) {
            // Forget files that are gone.
            std::lock_guard lock(mutex_);
            for (auto i = index_.begin(); i != index_.end();)
                i = (i->second.root == root && !i->second.remote && !seen.count(i->first)) ? index_.erase(i)
                                                                                           : std::next(i);
        }
        {
            std::lock_guard lock(mutex_);
            saveIndexLocked();
        }
        bump();
    }
}

SampleInfo SampleLibrary::withUser(const SampleInfo& s) const {
    SampleInfo out = s;
    // A pack reads as a collection nobody had to make.
    if (!s.pack.empty()) out.collections.push_back(s.pack);
    auto it = user_.find(s.path);
    if (it == user_.end()) return out;
    const auto& u = it->second;
    out.favorite = u.favorite;
    out.tags = u.tags;
    out.collections = u.collections;
    if (!s.pack.empty() && std::find(out.collections.begin(), out.collections.end(), s.pack) == out.collections.end()) {
        out.collections.push_back(s.pack);
        std::sort(out.collections.begin(), out.collections.end());
    }
    out.lastUsed = u.lastUsed;
    out.uses = u.uses;
    out.bpmSet = u.bpm;
    out.keySet = u.key;
    out.typeSet = u.type;
    out.categorySet = u.category;
    return out;
}

SampleSearchResult SampleLibrary::search(const SampleQuery& q) const {
    std::vector<std::string> include, exclude;
    {
        std::string word;
        std::istringstream in(lower(q.text));
        while (in >> word) {
            if (word.size() > 1 && word[0] == '-') exclude.push_back(word.substr(1));
            else include.push_back(word);
        }
    }
    const std::string key = normaliseKey(q.key);
    const std::string relKey = q.keyRelative ? relativeMinorOrMajor(key) : std::string();

    std::vector<SampleInfo> hits;
    {
        std::lock_guard lock(mutex_);
        for (const auto& [path, raw] : index_) {
            const SampleInfo s = withUser(raw);
            if (!q.root.empty() && s.root != q.root) continue;
            if (q.where == "here" && s.remote) continue;
            if (q.where == "away" && !s.remote) continue;
            if (!q.type.empty() && s.type() != q.type) continue;
            if (!q.category.empty() && s.category() != q.category) continue;
            if (q.favorites && !s.favorite) continue;
            if (!q.tag.empty() && std::find(s.tags.begin(), s.tags.end(), q.tag) == s.tags.end()) continue;
            if (!q.collection.empty() &&
                std::find(s.collections.begin(), s.collections.end(), q.collection) == s.collections.end())
                continue;
            if (q.bpmMin > 0.0 || q.bpmMax > 0.0) {
                const double b = s.bpm();
                if (b <= 0.0 || (q.bpmMin > 0.0 && b < q.bpmMin - 0.01) || (q.bpmMax > 0.0 && b > q.bpmMax + 0.01))
                    continue;
            }
            if (!key.empty() && s.key() != key && (relKey.empty() || s.key() != relKey)) continue;
            if (q.maxSeconds > 0.0 && s.analysis.seconds > q.maxSeconds) continue;
            if (!include.empty() || !exclude.empty()) {
                std::string hay = lower(s.name + " " + s.folder + " " + s.category() + " " + s.type() + " " + s.format);
                for (const auto& t : s.tags) hay += " " + lower(t);
                for (const auto& c : s.collections) hay += " " + lower(c);
                if (!s.key().empty()) hay += " " + lower(s.key());
                bool ok = true;
                for (const auto& w : include)
                    if (hay.find(w) == std::string::npos) ok = false;
                for (const auto& w : exclude)
                    if (hay.find(w) != std::string::npos) ok = false;
                if (!ok) continue;
            }
            hits.push_back(s);
        }
    }

    auto byName = [](const SampleInfo& a, const SampleInfo& b) {
        const auto la = lower(a.name), lb = lower(b.name);
        return la != lb ? la < lb : a.path < b.path;
    };
    if (q.sort == "bpm") {
        std::stable_sort(hits.begin(), hits.end(), byName);
        std::stable_sort(hits.begin(), hits.end(), [](const SampleInfo& a, const SampleInfo& b) {
            const double x = a.bpm() > 0 ? a.bpm() : 1e9, y = b.bpm() > 0 ? b.bpm() : 1e9;
            return x < y;
        });
    } else if (q.sort == "key") {
        std::stable_sort(hits.begin(), hits.end(), byName);
        std::stable_sort(hits.begin(), hits.end(), [](const SampleInfo& a, const SampleInfo& b) {
            const auto x = a.key().empty() ? std::string("~") : a.key();
            const auto y = b.key().empty() ? std::string("~") : b.key();
            return x < y;
        });
    } else if (q.sort == "length") {
        std::stable_sort(hits.begin(), hits.end(), byName);
        std::stable_sort(hits.begin(), hits.end(),
                         [](const SampleInfo& a, const SampleInfo& b) { return a.analysis.seconds < b.analysis.seconds; });
    } else if (q.sort == "recent") {
        std::stable_sort(hits.begin(), hits.end(), byName);
        std::stable_sort(hits.begin(), hits.end(),
                         [](const SampleInfo& a, const SampleInfo& b) { return a.lastUsed > b.lastUsed; });
    } else if (q.sort == "added") {
        std::stable_sort(hits.begin(), hits.end(), byName);
        std::stable_sort(hits.begin(), hits.end(),
                         [](const SampleInfo& a, const SampleInfo& b) { return a.modified > b.modified; });
    } else {
        std::sort(hits.begin(), hits.end(), byName);
    }

    SampleSearchResult r;
    r.total = hits.size();
    const size_t from = std::min(q.offset, hits.size());
    const size_t to = std::min(hits.size(), from + q.limit);
    r.samples.assign(std::make_move_iterator(hits.begin() + static_cast<long>(from)),
                     std::make_move_iterator(hits.begin() + static_cast<long>(to)));
    return r;
}

// Paths are stored as the scan found them (under a canonical root). Callers may
// name the same file through a symlink (on macOS /var is /private/var), so a
// path the index doesn't know is looked up again in canonical form.
static std::string canonicalPath(const std::string& path) {
    std::error_code ec;
    auto c = fs::weakly_canonical(fs::absolute(path, ec), ec);
    return ec ? path : c.string();
}

std::optional<SampleInfo> SampleLibrary::get(const std::string& path) const {
    std::lock_guard lock(mutex_);
    auto it = index_.find(path);
    if (it == index_.end()) it = index_.find(canonicalPath(path));
    if (it == index_.end()) return std::nullopt;
    return withUser(it->second);
}

std::vector<std::string> SampleLibrary::findByName(const std::string& fileName, int64_t bytes) const {
    const auto want = lower(fs::path(fileName).filename().string());
    std::vector<const SampleInfo*> found;
    std::lock_guard lock(mutex_);
    for (const auto& [path, s] : index_)
        if (lower(fs::path(path).filename().string()) == want) found.push_back(&s);
    std::stable_sort(found.begin(), found.end(), [&](const SampleInfo* a, const SampleInfo* b) {
        const bool sa = bytes >= 0 && a->bytes == bytes, sb = bytes >= 0 && b->bytes == bytes;
        if (sa != sb) return sa;
        return a->modified > b->modified;
    });
    std::vector<std::string> out;
    for (const auto* s : found) out.push_back(s->path);
    return out;
}

SampleLibrary::Facets SampleLibrary::facets() const {
    std::map<std::string, int> cats, tags, cols, keys;
    Facets f;
    std::lock_guard lock(mutex_);
    for (const auto& [path, raw] : index_) {
        const auto s = withUser(raw);
        ++f.total;
        if (s.remote) ++f.away;
        if (s.type() == "loop") ++f.loops;
        else ++f.oneShots;
        if (s.favorite) ++f.favorites;
        if (!s.category().empty()) ++cats[s.category()];
        if (!s.key().empty()) ++keys[s.key()];
        for (const auto& t : s.tags) ++tags[t];
        for (const auto& c : s.collections) ++cols[c];
    }
    // Collections and tags on files outside the library still count as names.
    for (const auto& [path, u] : user_) {
        if (index_.count(path)) continue;
        for (const auto& t : u.tags) tags[t] += 0;
        for (const auto& c : u.collections) cols[c] += 0;
    }
    auto list = [](const std::map<std::string, int>& m) {
        std::vector<Facet> v;
        for (const auto& [k, n] : m) v.push_back({k, n});
        return v;
    };
    f.categories = list(cats);
    f.tags = list(tags);
    f.collections = list(cols);
    f.keys = list(keys);
    return f;
}

std::optional<SampleInfo> SampleLibrary::update(const std::string& given, const Change& change, std::string& error) {
    bool known;
    std::string path = given;
    {
        std::lock_guard lock(mutex_);
        known = index_.count(path) > 0;
        if (!known) {
            path = canonicalPath(given);
            known = index_.count(path) > 0;
        }
    }
    if (!known) {
        std::error_code ec;
        if (!fs::is_regular_file(path, ec)) {
            error = "no file " + path;
            return std::nullopt;
        }
        std::string root;
        {
            std::lock_guard lock(mutex_);
            for (const auto& r : roots_)
                if (isUnder(path, r)) root = r;
        }
        auto info = analyseFile(path, root);
        if (!info) {
            error = "can't read " + path;
            return std::nullopt;
        }
        std::lock_guard lock(mutex_);
        index_[path] = std::move(*info);
    }
    std::lock_guard lock(mutex_);
    auto& u = user_[path];
    if (change.favorite) u.favorite = *change.favorite;
    if (change.tags) u.tags = uniqueSorted(*change.tags);
    if (change.collections) {
        u.collections = uniqueSorted(*change.collections);
        // The pack is always shown as a collection; it is not the user's to keep or drop.
        const auto& pack = index_[path].pack;
        u.collections.erase(std::remove(u.collections.begin(), u.collections.end(), pack), u.collections.end());
    }
    if (change.bpm) u.bpm = *change.bpm;
    if (change.key) {
        u.key = *change.key;
        if (u.key) u.key = normaliseKey(*u.key).empty() ? *u.key : normaliseKey(*u.key);
    }
    if (change.type) u.type = *change.type;
    if (change.category) u.category = *change.category;
    auto result = withUser(index_[path]);
    if (u.empty()) user_.erase(path);
    saveUserLocked();
    if (!known) saveIndexLocked();
    bump();
    return result;
}

void SampleLibrary::markUsed(const std::string& given) {
    std::lock_guard lock(mutex_);
    const std::string path = index_.count(given) ? given : canonicalPath(given);
    auto& u = user_[path];
    u.lastUsed = nowSeconds();
    ++u.uses;
    saveUserLocked();
    bump();
}

int SampleLibrary::renameCollection(const std::string& from, const std::string& to) {
    int n = 0;
    std::lock_guard lock(mutex_);
    for (auto it = user_.begin(); it != user_.end();) {
        auto& c = it->second.collections;
        if (std::find(c.begin(), c.end(), from) != c.end()) {
            c.erase(std::remove(c.begin(), c.end(), from), c.end());
            if (!to.empty()) c.push_back(to);
            c = uniqueSorted(c);
            ++n;
        }
        it = it->second.empty() ? user_.erase(it) : std::next(it);
    }
    if (n > 0) saveUserLocked();
    bump();
    return n;
}

// ---- known places and packs

std::vector<SampleSource> knownSampleSources(const std::string& home) {
    const fs::path h(home);
    std::vector<SampleSource> out = {
        {"splice", "Splice", (h / "Splice" / "sounds").string(), false},
        {"splice", "Splice", (h / "Documents" / "Splice" / "sounds").string(), false},
        {"splice-ableton", "Splice in Ableton Live",
         (h / "Music" / "Ableton" / "User Library" / "Samples" / "Splice").string(), false},
        {"splice-ableton", "Splice in Ableton Live",
         (h / "Documents" / "Ableton" / "User Library" / "Samples" / "Splice").string(), false},
    };
    std::error_code ec;
    for (auto& s : out) s.exists = !home.empty() && fs::is_directory(s.path, ec);
    // One row per id: the place that exists, else the first.
    std::vector<SampleSource> one;
    for (const auto& s : out) {
        auto it = std::find_if(one.begin(), one.end(), [&](const SampleSource& o) { return o.id == s.id; });
        if (it == one.end()) one.push_back(s);
        else if (!it->exists && s.exists) *it = s;
    }
    return one;
}

std::string samplePackOf(const std::string& folders) {
    std::vector<std::string> parts;
    std::string part;
    for (char c : folders) {
        if (c == '/' || c == '\\') {
            if (!part.empty()) parts.push_back(part);
            part.clear();
        } else {
            part += c;
        }
    }
    if (!part.empty()) parts.push_back(part);
    for (size_t i = parts.size(); i-- > 0;)
        if (lower(parts[i]) == "packs" && i + 1 < parts.size()) return parts[i + 1];
    return {};
}

// ---- samples kept somewhere else

int SampleLibrary::addRemote(const std::string& provider, std::vector<SampleInfo> samples) {
    int listed = 0, changed = 0;
    std::error_code ec;
    std::lock_guard lock(mutex_);
    for (auto& s : samples) {
        if (s.path.empty() || !fs::path(s.path).is_absolute() || !isSampleFile(s.path)) continue;
        auto it = index_.find(s.path);
        if (it != index_.end() && !it->second.remote) continue;  // already here
        if (fs::exists(s.path, ec)) continue;                    // here, and the next scan takes it in
        ++listed;
        // Listing the same thing again changes nothing (and wakes nobody).
        if (it != index_.end() && it->second.provider == provider && it->second.bytes == s.bytes &&
            it->second.analysis.seconds == s.analysis.seconds && it->second.analysis.bpm == s.analysis.bpm &&
            it->second.analysis.key == s.analysis.key && it->second.analysis.type == s.analysis.type &&
            it->second.analysis.category == s.analysis.category)
            continue;
        s.name = fs::path(s.path).stem().string();
        s.format = extensionOf(s.path);
        s.root.clear();
        for (const auto& r : roots_)
            if (isUnder(s.path, r)) s.root = r;
        const auto parent = fs::path(s.path).parent_path();
        if (!s.root.empty()) {
            const auto rel = parent.lexically_relative(s.root).generic_string();
            s.folder = rel == "." ? std::string() : rel;
        } else {
            s.folder = parent.filename().string();
        }
        s.pack = samplePackOf(parent.generic_string());
        s.remote = true;
        s.provider = provider;
        s.fetching = it != index_.end() && it->second.fetching;
        s.error.clear();
        if (s.analysis.type != "loop") s.analysis.type = "one-shot";
        index_[s.path] = std::move(s);
        ++changed;
    }
    if (changed > 0) {
        saveIndexLocked();
        bump();
    }
    return listed;
}

int SampleLibrary::removeRemote(const std::string& provider, const std::vector<std::string>& paths) {
    int n = 0;
    std::lock_guard lock(mutex_);
    const std::set<std::string> only(paths.begin(), paths.end());
    for (auto i = index_.begin(); i != index_.end();) {
        const auto& s = i->second;
        if (s.remote && s.provider == provider && (only.empty() || only.count(s.path))) {
            i = index_.erase(i);
            ++n;
        } else {
            ++i;
        }
    }
    if (n > 0) {
        saveIndexLocked();
        bump();
    }
    return n;
}

bool SampleLibrary::requestFetch(const std::string& path, std::string& provider) {
    std::lock_guard lock(mutex_);
    auto it = index_.find(path);
    if (it == index_.end() || !it->second.remote) return false;
    provider = it->second.provider;
    it->second.fetching = true;
    it->second.error.clear();
    bump();
    return true;
}

std::optional<SampleInfo> SampleLibrary::arrived(const std::string& path, const std::string& failure,
                                                 std::string& error) {
    if (!failure.empty()) {
        std::lock_guard lock(mutex_);
        auto it = index_.find(path);
        if (it == index_.end() || !it->second.remote) {
            error = "not waiting for " + path;
            return std::nullopt;
        }
        it->second.fetching = false;
        it->second.error = failure;
        bump();
        return withUser(it->second);
    }
    std::error_code ec;
    if (!fs::is_regular_file(path, ec) || !isSampleFile(path)) {
        error = "no sample at " + path;
        return std::nullopt;
    }
    std::string root;
    {
        std::lock_guard lock(mutex_);
        for (const auto& r : roots_)
            if (isUnder(path, r)) root = r;
    }
    auto info = analyseFile(path, root);
    if (!info) {
        error = "can't read " + path;
        return std::nullopt;
    }
    std::lock_guard lock(mutex_);
    index_[path] = std::move(*info);
    saveIndexLocked();
    bump();
    return withUser(index_[path]);
}

// ---- noticing new files

// Changes whenever a file or folder is added to, removed from or renamed in
// any folder under `root`: a folder's modification time moves then, so only
// folders are looked at.
std::string SampleLibrary::folderStamp(const std::string& root) const {
    std::error_code ec;
    uint64_t h = 1469598103934665603ull;
    auto mix = [&h](uint64_t v) {
        h ^= v;
        h *= 1099511628211ull;
    };
    int64_t folders = 1;
    mix(static_cast<uint64_t>(fs::last_write_time(root, ec).time_since_epoch().count()));
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        if (stopWatch_) break;
        if (!it->is_directory(ec)) continue;
        const auto name = it->path().filename().string();
        if (!name.empty() && name[0] == '.') {
            it.disable_recursion_pending();
            continue;
        }
        ++folders;
        mix(std::hash<std::string>{}(it->path().string()));
        mix(static_cast<uint64_t>(fs::last_write_time(it->path(), ec).time_since_epoch().count()));
    }
    return std::to_string(folders) + ":" + std::to_string(h);
}

void SampleLibrary::watchThread() {
    std::map<std::string, std::string> stamps;
    std::map<std::string, int> settle;
    while (!stopWatch_) {
        std::vector<std::string> all;
        bool busy;
        {
            std::lock_guard lock(mutex_);
            all = roots_;
            busy = status_.scanning;
        }
        if (!busy) {
            for (const auto& r : all) {
                const auto now = folderStamp(r);
                if (stopWatch_) return;
                auto it = stamps.find(r);
                // A file being downloaded moves its folder's time once, when it
                // appears, and then only grows. So after a change the folder is
                // scanned on the next two rounds as well: a scan is cheap for
                // files it knows, and takes in a file again once its size or
                // time has moved.
                if (it != stamps.end() && it->second != now) settle[r] = 3;
                stamps[r] = now;
                if (settle[r] > 0) {
                    --settle[r];
                    scan(r);
                }
            }
        }
        const int ms = watchMs_.load();
        for (int waited = 0; waited < ms && !stopWatch_; waited += 50)
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

void SampleLibrary::setWatch(double seconds) {
    stopWatch_ = true;
    if (watch_.joinable()) watch_.join();
    stopWatch_ = false;
    watchMs_ = seconds > 0.0 ? std::max(50, static_cast<int>(seconds * 1000.0)) : 0;
    if (watchMs_ > 0) watch_ = std::thread([this] { watchThread(); });
}

// ---- files

void SampleLibrary::loadLocked() {
    if (dataDir_.empty()) return;
    const fs::path dir(dataDir_);
    const auto user = readJson(dir / "user.json");
    const json userRoots = user.value("roots", json::array());
    for (const auto& r : userRoots)
        if (r.is_string()) roots_.push_back(r.get<std::string>());
    const json userSamples = user.value("samples", json::object());
    for (const auto& [path, u] : userSamples.items()) {
        if (!u.is_object()) continue;
        UserData d;
        d.favorite = u.value("favorite", false);
        for (const auto& t : u.value("tags", json::array()))
            if (t.is_string()) d.tags.push_back(t.get<std::string>());
        for (const auto& t : u.value("collections", json::array()))
            if (t.is_string()) d.collections.push_back(t.get<std::string>());
        d.lastUsed = u.value("lastUsed", int64_t{0});
        d.uses = u.value("uses", 0);
        if (u.contains("bpm") && u["bpm"].is_number()) d.bpm = u["bpm"].get<double>();
        if (u.contains("key") && u["key"].is_string()) d.key = u["key"].get<std::string>();
        if (u.contains("type") && u["type"].is_string()) d.type = u["type"].get<std::string>();
        if (u.contains("category") && u["category"].is_string()) d.category = u["category"].get<std::string>();
        if (!d.empty()) user_[path] = std::move(d);
    }
    const auto index = readJson(dir / "index.json");
    if (index.value("version", 0) != 1) return;  // an older analysis: rescan
    const json indexSamples = index.value("samples", json::array());
    for (const auto& j : indexSamples) {
        try {
            SampleInfo s;
            s.path = j.at("path").get<std::string>();
            s.name = fs::path(s.path).stem().string();
            s.format = extensionOf(s.path);
            s.root = j.value("root", "");
            s.folder = j.value("folder", "");
            s.bytes = j.value("bytes", int64_t{0});
            s.modified = j.value("modified", int64_t{0});
            s.error = j.value("error", "");
            s.pack = samplePackOf(fs::path(s.path).parent_path().generic_string());
            s.remote = j.value("remote", false);
            s.provider = j.value("provider", "");
            auto& a = s.analysis;
            a.seconds = j.value("seconds", 0.0);
            a.sampleRate = j.value("rate", 0.0);
            a.channels = j.value("channels", 0);
            a.peak = j.value("peak", 0.0f);
            a.loudness = j.value("loudness", 0.0f);
            a.bpm = j.value("bpm", 0.0);
            a.bpmFrom = j.value("bpmFrom", "");
            a.key = j.value("key", "");
            a.keyFrom = j.value("keyFrom", "");
            a.type = j.value("type", "one-shot");
            a.category = j.value("category", "");
            a.onsets = j.value("onsets", 0);
            a.overview = fromBase64(j.value("overview", ""));
            index_[s.path] = std::move(s);
        } catch (const json::exception&) {
        }
    }
    status_.samples = static_cast<int64_t>(index_.size());
}

void SampleLibrary::saveIndexLocked() const {
    if (dataDir_.empty()) return;
    json list = json::array();
    for (const auto& [path, s] : index_) {
        const auto& a = s.analysis;
        json j = {{"path", s.path},
                  {"root", s.root},
                  {"folder", s.folder},
                  {"bytes", s.bytes},
                  {"modified", s.modified},
                  {"seconds", a.seconds},
                  {"rate", a.sampleRate},
                  {"channels", a.channels},
                  {"peak", a.peak},
                  {"loudness", a.loudness},
                  {"type", a.type},
                  {"onsets", a.onsets},
                  {"overview", toBase64(a.overview)}};
        if (a.bpm > 0) j["bpm"] = a.bpm, j["bpmFrom"] = a.bpmFrom;
        if (!a.key.empty()) j["key"] = a.key, j["keyFrom"] = a.keyFrom;
        if (!a.category.empty()) j["category"] = a.category;
        if (!s.error.empty()) j["error"] = s.error;
        if (s.remote) j["remote"] = true, j["provider"] = s.provider;
        list.push_back(std::move(j));
    }
    writeAtomically(fs::path(dataDir_) / "index.json",
                    json{{"format", "signalbox-sample-index"}, {"version", 1}, {"samples", list}}.dump());
}

void SampleLibrary::saveUserLocked() const {
    if (dataDir_.empty()) return;
    json samples = json::object();
    for (const auto& [path, u] : user_) {
        json j = json::object();
        if (u.favorite) j["favorite"] = true;
        if (!u.tags.empty()) j["tags"] = u.tags;
        if (!u.collections.empty()) j["collections"] = u.collections;
        if (u.lastUsed) j["lastUsed"] = u.lastUsed;
        if (u.uses) j["uses"] = u.uses;
        if (u.bpm) j["bpm"] = *u.bpm;
        if (u.key) j["key"] = *u.key;
        if (u.type) j["type"] = *u.type;
        if (u.category) j["category"] = *u.category;
        samples[path] = std::move(j);
    }
    writeAtomically(fs::path(dataDir_) / "user.json",
                    json{{"format", "signalbox-sample-library"}, {"version", 1}, {"roots", roots_}, {"samples", samples}}
                        .dump(2));
}

}  // namespace signalbox
