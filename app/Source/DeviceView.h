// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <map>
#include <set>
#include <juce_gui_basics/juce_gui_basics.h>

#include "LibraryItem.h"
#include <memory>
#include <string>
#include <vector>

#include "signalbox/Session.h"

namespace signalbox::app {

// A first guess at a device's key knobs (at most `max`), until someone picks
// their own: well-known names first, then other real-looking ones, skipping
// meters, editor pages and buttons that plugins expose as parameters.
std::vector<std::string> guessKeyKnobs(const std::vector<ParameterValueInfo>& params, size_t max);

// The device chain of one strip (a track, a bus or the master), docked
// under the arrange view: one card per slot, left to right in the order the
// audio flows. In a side rail (narrow and tall) the cards stack top to bottom
// instead.
//
// Each card shows one of three views, remembered per slot in the project:
//   compact (the default)  a power button, the name, and a few key knobs:
//                          the ones the user chose ("Show when collapsed")
//                          or, until then, a guess at the useful ones
//   full                   every parameter (with a filter for long lists)
//   folded                 just a title strip
// Double-click a card to open its own window (a plugin's editor, the Drum
// Machine's pads and steps; other devices toggle between compact and full).
// Drag a card by its name onto another to move it in the chain. Right-click
// a knob to put it on the mix strip, MIDI-learn it, or choose it as a key
// knob. Empty places show nothing: devices dropped from the Library go where
// they belong, and right-clicking the chain adds one.
//
// Everything goes through the Session (and its undo), like the other views.
class DeviceView final : public juce::Component,
                         public juce::DragAndDropContainer,
                         public juce::DragAndDropTarget,
                         private juce::Timer {
public:
    struct Host {
        std::function<void(const std::string& bus, int slot, juce::Component& target)> busSlotMenu;
        std::function<void(const std::string& track, int slot, juce::Component& target)> trackSlotMenu;
        std::function<void(const std::string& track)> openEditors;
        // Opens the plugin editor window of one slot (tracks only for now).
        std::function<void(const std::string& strip, int slot)> openSlotEditor;
        // Racks: offers devices to add to a chain, and opens a device's window inside a rack.
        std::function<void(bool instruments, juce::Component& target, std::function<void(const SlotSpec&)>)> chooseDevice;
        std::function<void(const std::string& strip, int slot, const std::string& deviceId)> openRackDeviceEditor;
        // MIDI effects (in front of a track's instrument): the menu to add one
        // (index -1) or replace one, and a plugin effect's own window.
        std::function<void(const std::string& track, int index, juce::Component& target)> midiFxMenu;
        std::function<void(const std::string& track, int index)> openMidiFxEditor;
        // Adds a MIDI effect's Presets submenu to its card's menu (nothing for an effect that keeps none here).
        std::function<void(const std::string& track, int index, juce::PopupMenu& menu)> midiFxPresetItems;
        std::function<void(const juce::String&)> log;
        // What a sound is, in a sentence, for the tip on its card's title ("" when nobody knows).
        std::function<juce::String(const std::string& kind, const std::string& name, const std::string& path)> about;
        // The preset a sound module's parameters sit on, shown beside its name on the card ("" for none).
        std::function<juce::String(const std::string& kind, const std::string& path, const std::vector<ParameterValueInfo>& now)> preset;
        // Opens the presets of the sound in a slot as a menu at a place on a card (a click on the preset's name).
        std::function<void(const std::string& strip, int slot, juce::Component& target, juce::Rectangle<int> at)> presetMenu;
        // Moves the sound in a slot to its next (by 1) or previous (by -1) preset: the arrows beside the name.
        std::function<void(const std::string& strip, int slot, int by)> stepPreset;
        // A library item (plugin, sound, file) dropped on a strip; slot -1
        // means "wherever it fits".
        std::function<void(const std::string& strip, int slot, const LibraryItem& item)> dropItem;
        // Closes a strip's plugin windows (its devices are about to move or go).
        std::function<void(const std::string& strip)> closeEditors;
    };

    DeviceView(Session& session, Host host);
    ~DeviceView() override;

    // Shows this strip's chain (a track id or a group id).
    void showStrip(const std::string& strip);
    const std::string& strip() const { return strip_; }
    // Show-safe: on/off, wet/dry and parameter knobs stay live; loading,
    // clearing, reordering, pinning and MIDI learn are locked.
    void setLocked(bool locked) {
        locked_ = locked;
        refresh();
    }

    void resized() override;
    void paint(juce::Graphics& g) override;
    // Selected devices: Delete/Backspace removes them, Cmd-C/V copy and
    // paste, Cmd-D duplicates, Esc deselects.
    bool keyPressed(const juce::KeyPress& key) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void paintOverChildren(juce::Graphics& g) override;

    // Library items dropped anywhere on the chain that no device card takes
    // go where they belong (see placeItem); dragged cards go to the end.
    bool isInterestedInDragSource(const SourceDetails& d) override;
    void itemDragEnter(const SourceDetails& d) override;
    void itemDragExit(const SourceDetails& d) override;
    void itemDropped(const SourceDetails& d) override;
    // Where a library item belongs on this strip: a MIDI effect at the end of
    // the MIDI-effect chain, an instrument in the instrument slot, an audio
    // effect after the last device. Logs why when it can't go here.
    void placeItem(const LibraryItem& item);

    // A card in the row: it knows how much room it needs.
    class Tile : public juce::Component {
    public:
        virtual int preferredWidth(int height) const = 0;
        virtual int preferredHeight(int width) const = 0;
        // What selects it: "s<slot>" for a slot's card, "f<index>" for a
        // MIDI effect.
        virtual std::string key() const { return {}; }
    };
    class Card;
    class FxCard;

private:
    friend class Card;
    friend class FxCard;
    // A library item dropped between two devices: it goes in at `at`, and the
    // devices from there on move along one. A card dragged to sit before `at`.
    void insertItem(int at, const LibraryItem& item);
    void moveBefore(int from, int at);
    // Selection. press() on mouse down, release() on a click without a drag.
    void press(const std::string& key, const juce::ModifierKeys& mods);
    void release(const std::string& key, const juce::ModifierKeys& mods);
    bool isSelected(const std::string& key) const { return selected_.count(key) > 0; }
    void setSelection(std::set<std::string> keys);
    std::vector<int> selectedSlots() const;  // ascending
    std::vector<int> selectedFx() const;     // ascending
    // Dragged cards land before slot `at` (the dragged one, or every
    // selected one when it is selected); copy keeps the originals.
    void placeSlots(int dragged, int at, bool copy);
    void placeFx(int dragged, int at, bool copy);
    void deleteSelected();
    void copySelected();
    void paste();
    void duplicateSelected();
    int slotCount() const;
    std::vector<Tile*> tiles() const;  // in the order they show
    void timerCallback() override;
    void refresh();
    void rebuildStripList();
    void chainMenu();
    bool stripIsTrack(bool* midi) const;

    // Per-slot view state, kept in the project's "ui" JSON under "devices".
    struct CardState {
        std::string view = "compact";  // "compact", "full" or "folded"
        std::vector<std::string> keys;  // parameter ids shown when compact; empty: guess
        bool keysChosen = false;
        bool rackMods = false;  // a rack shows its modulators, not its chains
    };
    CardState cardState(int slot, const juce::String& name) const;
    void setCardState(int slot, const juce::String& name, const CardState& state);

    Session& session_;
    Host host_;
    std::string strip_;
    bool chosen_ = false;  // someone picked strip_ (else it follows the first track)
    juce::ComboBox stripBox_;
    std::vector<std::string> stripIds_;
    juce::Viewport viewport_;
    struct Cards final : juce::Component, juce::SettableTooltipClient {};
    Cards cards_;
    std::vector<std::unique_ptr<Card>> cardList_;
    std::vector<std::unique_ptr<Tile>> fxList_;  // MIDI effects
    std::unique_ptr<class ModulationPanel> modPanel_;  // the strip's modulators, when it has any
    int nextSlot_ = 1;                           // where a new effect goes: after the last loaded device
    bool dragOver_ = false;                      // a drop on the chain itself is coming
    std::set<std::string> selected_;             // Tile::key()s
    std::string anchor_;                         // where a Shift-click range starts
    std::map<std::string, bool> fxOpen_;          // "track:index:name" -> showing every control
    juce::String signature_;  // what the cards were built for
    bool locked_ = false;
    bool stacked_ = false;  // narrow and tall: cards top to bottom
    std::map<std::string, std::string> selectedChains_;  // "strip:slot" -> the rack chain shown
    std::map<std::string, std::string> selectedMods_;    // "strip:slot" -> the rack modulator shown
    std::map<std::string, bool> showMods_;               // "strip:slot" -> the rack shows its modulators
};

}  // namespace signalbox::app
