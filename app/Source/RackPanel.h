// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "signalbox/Rack.h"
#include "signalbox/Session.h"

namespace signalbox::app {

// The inside of a rack's card in the Devices view, when the card is open
// all the way: its chains on the left (power, name, volume; click one to
// see its devices; right-click for zones), then the chosen chain's devices
// as small cards with their key knobs. Right-click any device knob to map it
// to a macro; right-click a macro (on the rack's card) to rename it or set
// the range of what it moves.
//
// Every change goes through Session::setRack (one undo step each), so
// devices that stay keep running.
class RackPanel final : public juce::Component {
public:
    struct Host {
        Session* session = nullptr;
        std::string strip;
        int slot = 0;
        bool locked = false;  // show-safe: knobs stay live, the structure is locked
        // Offers devices to add (instruments or effects) and calls back with the pick.
        std::function<void(bool instruments, juce::Component& target, std::function<void(const SlotSpec&)>)> chooseDevice;
        std::function<void(const std::string& deviceId)> openDeviceEditor;
        std::function<void(const juce::String&)> log;
        std::string* selectedChain = nullptr;  // kept by the Devices view between rebuilds
    };

    RackPanel(Host host, const RackSpec& spec, std::map<std::string, std::string> errors,
              const std::vector<ParameterValueInfo>& params);
    ~RackPanel() override;

    // The width it needs at this height.
    int preferredWidth(int height) const;
    void update(const std::vector<ParameterValueInfo>& params, const std::pair<std::string, std::string>& learning);
    // The menu for a macro knob on the rack's card (rename, mappings).
    void macroMenu(int macro, std::function<void(juce::PopupMenu&)> addStandardItems,
                   std::function<void(int)> standardResult);

    void paint(juce::Graphics& g) override;
    void resized() override;

    class ChainRow;
    class DeviceTile;

    // Edits a copy of the rack and sends it to the session.
    void edit(const std::function<void(RackSpec&)>& change, const char* what);

private:
    friend class ChainRow;
    friend class DeviceTile;
    void rebuildDevices();
    const RackSpec::Chain* selected() const;
    void editZone(const std::string& chainId, const char* which, juce::Component& target);
    void renameChain(const std::string& chainId);
    void addChain();

    Host host_;
    RackSpec spec_;
    std::map<std::string, std::string> errors_;
    std::vector<ParameterValueInfo> params_;
    std::vector<std::unique_ptr<ChainRow>> rows_;
    std::vector<std::unique_ptr<DeviceTile>> tiles_;
    juce::TextButton addChain_{"+ Chain"};
    juce::TextButton addDevice_{"+"};
    juce::Rectangle<int> listArea_, devicesArea_;
    std::unique_ptr<juce::AlertWindow> prompt_;
};

}  // namespace signalbox::app
