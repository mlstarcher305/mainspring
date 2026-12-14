// The built-in project templates open with their bundled sounds loaded and set.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "signalbox/FaustModule.h"
#include "signalbox/Session.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {
constexpr double kRate = 48000.0;
std::string modulePath(const std::string& rel) { return std::string(SIGNALBOX_MODULES_DIR) + "/" + rel; }
}  // namespace

TEST_SUITE("modules") {
    // The templates in templates/ name bundled sounds by their place in modules/.
    // The server's contract tests run without Faust, so the loading is checked here.
    TEST_CASE("the sounds a built-in template names load and take the values it sets") {
        const fs::path templates = fs::path(SIGNALBOX_MODULES_DIR).parent_path() / "templates";
        int files = 0;
        for (const auto& entry : fs::directory_iterator(templates)) {
            if (entry.path().extension() != ".json") continue;
            const std::string id = entry.path().stem().string();
            CAPTURE(id);
            std::ifstream in(entry.path());
            auto doc = nlohmann::json::parse(in, nullptr, false);
            REQUIRE(doc.is_object());
            // What the server does when it starts: places in modules/ become full paths.
            int sounds = 0;
            auto full = [&](nlohmann::json& slot) {
                if (!slot.contains("path")) return;
                const std::string rel = slot["path"].get<std::string>();
                REQUIRE_MESSAGE(fs::exists(modulePath(rel)), rel << " is not a bundled module");
                slot["path"] = modulePath(rel);
                ++sounds;
            };
            for (auto& t : doc["tracks"])
                if (t.contains("slots"))
                    for (auto& slot : t["slots"]) full(slot);
            if (doc.contains("mixer"))
                for (auto& g : doc["mixer"]["groups"])
                    if (g.contains("slots"))
                        for (auto& slot : g["slots"]) full(slot);
            if (sounds == 0) continue;  // Empty and Song starter use built-in sounds only
            ++files;

            Session s;
            s.registerSlotLoader("faust", [](const SlotSpec& spec, double sampleRate, int) {
                SlotLoadResult r;
                std::ifstream f(spec.path);
                if (!f) {
                    r.error = "cannot read " + spec.path;
                    return r;
                }
                std::stringstream ss;
                ss << f.rdbuf();
                auto c = compileFaust(ss.str(), spec.name.empty() ? "faust" : spec.name, sampleRate);
                r.processor = std::move(c.processor);
                r.error = c.error;
                return r;
            });
            s.prepare(kRate, 256, 0, 2);
            s.addBuiltinTemplate(id, doc.dump());
            std::string error;
            REQUIRE_MESSAGE(s.newFromTemplate(id, error), error);
            // Every value the template sets has arrived once its sound has loaded.
            struct Want {
                std::string strip, param;
                int slot;
                float value;
            };
            std::vector<Want> wants;
            auto collect = [&](const std::string& strip, const nlohmann::json& m) {
                if (!m.contains("parameters")) return;
                for (auto it = m["parameters"].begin(); it != m["parameters"].end(); ++it) {
                    const std::string key = it.key();
                    const auto at = key.find(':');
                    REQUIRE(at != std::string::npos);
                    wants.push_back({strip, key.substr(at + 1), std::stoi(key.substr(0, at)), it.value().get<float>()});
                }
            };
            if (doc.contains("mixer")) {
                for (auto it = doc["mixer"]["tracks"].begin(); it != doc["mixer"]["tracks"].end(); ++it) collect(it.key(), it.value());
                for (const auto& g : doc["mixer"]["groups"]) collect(g["id"].get<std::string>(), g);
            }
            auto settled = [&] {
                for (const auto& t : s.state().tracks)
                    for (const auto& slot : t.slots)
                        if (slot.loading) return false;
                for (const auto& w : wants)
                    if (s.parameters(w.strip, w.slot).empty()) return false;
                return true;
            };
            std::vector<float> l(256), r(256);
            float* out[2] = {l.data(), r.data()};
            for (int i = 0; i < 6000 && !settled(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                s.idle();
                s.process(nullptr, 0, out, 2, 256);
            }
            for (const auto& t : s.state().tracks) {
                CAPTURE(t.name);
                for (const auto& slot : t.slots) {
                    CHECK_FALSE(slot.loading);
                    CHECK(slot.error == "");
                    if (slot.spec.kind == "faust") CHECK_FALSE(slot.loadedName.empty());
                }
                if (t.kind != "audio") CHECK_FALSE(t.slots[0].loadedName.empty());
            }
            for (const auto& w : wants) {
                CAPTURE(w.strip);
                CAPTURE(w.slot);
                CAPTURE(w.param);
                const auto params = s.parameters(w.strip, w.slot);
                const auto p = std::find_if(params.begin(), params.end(), [&](const ParameterValueInfo& x) { return x.info.id == w.param; });
                REQUIRE(p != params.end());
                CHECK(w.value >= std::min(p->info.min, p->info.max) - 1e-6f);
                CHECK(w.value <= std::max(p->info.min, p->info.max) + 1e-6f);
                CHECK(p->value == doctest::Approx(w.value).epsilon(1e-4));
            }
        }
        CHECK(files >= 5);
    }
}
