// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Workbench.h"

#include <algorithm>
#include <set>

#include "Theme.h"

namespace signalbox::app {

using nlohmann::json;

namespace {
constexpr int kMargin = 6;
constexpr int kEdge = 6;  // the grab zone on a rail's inner edge
}  // namespace

// ------------------------------------------------------------------ dock

// One region: a bar with a tab per view, a menu button and a close button,
// and the active view under it. The bottom dock resizes by dragging its bar;
// the rails by dragging their inner edge.
class Workbench::Dock final : public juce::Component {
public:
    Dock(Workbench& owner, std::string name) : owner_(owner), name_(std::move(name)) {
        menu_.onClick = [this] {
            const auto id = owner_.activeShown(*owner_.region(name_));
            if (!id.empty()) owner_.viewMenu(id).showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&menu_));
        };
        close_.onClick = [this] { owner_.closeRegion(name_); };
        addAndMakeVisible(menu_);
        addAndMakeVisible(close_);
    }

    void show(juce::Component* c) {
        if (content_ != c && content_ && content_->getParentComponent() == this) content_->setVisible(false);
        content_ = c;
        if (c) {
            if (c->getParentComponent() != this) addChildComponent(c);
            c->setVisible(true);
        }
        resized();
        repaint();
    }
    juce::Component* content() const { return content_; }

    void paint(juce::Graphics& g) override {
        const auto& t = Theme::current();
        g.setColour(t.panel);
        g.fillRect(getLocalBounds());
        auto bar = barArea();
        g.setColour(t.header);
        g.fillRect(bar);
        g.setColour(t.border);
        g.drawRect(getLocalBounds());
        g.drawHorizontalLine(bar.getBottom() - 1, static_cast<float>(bar.getX()), static_cast<float>(bar.getRight()));
        tabs_.clear();
        const auto* r = owner_.region(name_);
        if (!r) return;
        const auto active = owner_.activeShown(*r);
        const auto font = t.font(t.fontSize, true);
        int x = bar.getX() + 4;
        const int right = menu_.getX() - 4;
        for (const auto& id : owner_.shownTabs(*r)) {
            const auto title = owner_.titleOf(id);
            // Each tab: the view's icon, then its title.
            const int w = std::min(right - x, juce::GlyphArrangement::getStringWidthInt(font, title) + 20 + kTabIcon + 6);
            if (w < 24) break;
            const juce::Rectangle<int> tab(x, bar.getY(), w, bar.getHeight());
            tabs_.push_back({id, tab});
            const bool on = id == active;
            g.setColour(on ? t.text : t.textDim);
            auto inner = tab.reduced(10, 0);
            owner_.drawViewIcon(g, id, inner.removeFromLeft(kTabIcon).withSizeKeepingCentre(kTabIcon, kTabIcon).toFloat());
            inner.removeFromLeft(6);
            g.setFont(font);
            g.drawText(title, inner, juce::Justification::centredLeft, true);
            if (on) {
                g.setColour(t.accent);
                g.fillRect(tab.getX() + 6, tab.getBottom() - 3, tab.getWidth() - 12, 2);
            }
            x += w;
        }
        // A grip in the middle of the bottom dock's bar, as before.
        if (name_ == "bottom" && !owner_.locked_) {
            g.setColour(t.textDim);
            const float cx = static_cast<float>(std::max(x + 20, bar.getCentreX())), cy = static_cast<float>(bar.getCentreY());
            if (cx + 12 < static_cast<float>(right))
                for (int i = -1; i <= 1; ++i) g.fillEllipse(cx + static_cast<float>(i) * 6.0f - 1.5f, cy - 1.5f, 3.0f, 3.0f);
        }
    }

    void resized() override {
        auto bar = barArea();
        close_.setBounds(bar.removeFromRight(kBarHeight).reduced(3));
        menu_.setBounds(bar.removeFromRight(kBarHeight).reduced(3));
        if (content_) content_->setBounds(contentArea());
    }

    void mouseMove(const juce::MouseEvent& e) override { setMouseCursor(cursorAt(e.getPosition())); }

    void mouseDown(const juce::MouseEvent& e) override {
        resizing_ = false;
        startSize_ = owner_.region(name_)->size;
        if (e.mods.isPopupMenu()) {
            if (const auto id = tabAt(e.getPosition()); !id.empty())
                owner_.viewMenu(id).showMenuAsync(juce::PopupMenu::Options().withMousePosition());
            return;
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (owner_.locked_ || e.mods.isPopupMenu() || !grabbable(e.mouseDownPosition.toInt())) return;
        if (!resizing_ && e.getDistanceFromDragStart() < 3) return;
        resizing_ = true;
        auto* r = owner_.region(name_);
        const int delta = name_ == "bottom" ? -e.getDistanceFromDragStartY()
                          : name_ == "left" ? e.getDistanceFromDragStartX()
                                            : -e.getDistanceFromDragStartX();
        r->size = owner_.clampSize(name_, startSize_ + delta);
        owner_.resized();
    }

    void mouseUp(const juce::MouseEvent& e) override {
        if (resizing_) {
            resizing_ = false;
            owner_.changed();
            return;
        }
        if (e.mods.isPopupMenu() || e.mouseWasDraggedSinceMouseDown()) return;
        if (const auto id = tabAt(e.getPosition()); !id.empty()) {
            owner_.region(name_)->active = id;
            owner_.changed();
        }
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        if (barArea().contains(e.getPosition()) && tabAt(e.getPosition()).empty()) owner_.closeRegion(name_);
    }

private:
    juce::Rectangle<int> barArea() const {
        auto r = getLocalBounds();
        if (name_ == "left") r.removeFromRight(kEdge);
        if (name_ == "right") r.removeFromLeft(kEdge);
        return r.removeFromTop(kBarHeight);
    }
    juce::Rectangle<int> contentArea() const {
        auto r = getLocalBounds();
        if (name_ == "left") r.removeFromRight(kEdge);
        if (name_ == "right") r.removeFromLeft(kEdge);
        r.removeFromTop(kBarHeight);
        return r.reduced(1, 0).withTrimmedBottom(1);
    }
    bool onEdge(juce::Point<int> p) const {
        if (name_ == "left") return p.x >= getWidth() - kEdge;
        if (name_ == "right") return p.x < kEdge;
        return false;
    }
    bool grabbable(juce::Point<int> p) const {
        if (name_ == "bottom") return barArea().contains(p) && p.x < menu_.getX();
        return onEdge(p);
    }
    juce::MouseCursor cursorAt(juce::Point<int> p) const {
        if (owner_.locked_) return juce::MouseCursor::NormalCursor;
        if (onEdge(p)) return juce::MouseCursor::LeftRightResizeCursor;
        if (name_ == "bottom" && grabbable(p) && tabAt(p).empty()) return juce::MouseCursor::UpDownResizeCursor;
        return juce::MouseCursor::NormalCursor;
    }
    std::string tabAt(juce::Point<int> p) const {
        for (const auto& [id, r] : tabs_)
            if (r.contains(p)) return id;
        return {};
    }

    static constexpr int kTabIcon = 16;

    Workbench& owner_;
    std::string name_;
    juce::Component* content_ = nullptr;
    IconButton menu_{"menu", "Move this view to another region, or float it"};
    IconButton close_{"close", "Close (double-click the bar too)"};
    std::vector<std::pair<std::string, juce::Rectangle<int>>> tabs_;
    bool resizing_ = false;
    int startSize_ = 0;
};

// ------------------------------------------------------------------ icon strip

// The icon strip on the far side of a rail (an "activity bar"). It stays when
// the rail is closed, so every view on that rail can be found: one icon per
// view, lit while it shows. A click opens the view, a second click closes the
// rail; drag an icon to reorder it or onto the other strip to move it there;
// right-click for the view's menu (hide, move to the bottom dock, float).
class Workbench::Strip final : public juce::Component, public juce::TooltipClient {
public:
    Strip(Workbench& owner, std::string name) : owner_(owner), name_(std::move(name)) {}

    static constexpr int kCell = 36;    // icon cell on a side strip
    static constexpr int kWide = 112;   // icon + title cell on the bottom strip

    bool horizontal() const { return name_ == "bottom"; }

    std::vector<std::string> ids() const {
        const auto* r = owner_.region(name_);
        return r ? owner_.shownTabs(*r) : std::vector<std::string>();
    }

    juce::Rectangle<int> cell(int i) const {
        if (horizontal()) return {4 + i * kWide, 0, kWide, getHeight()};
        return {0, 4 + i * kCell, getWidth(), kCell};
    }

    int indexAt(juce::Point<int> p) const {
        if (horizontal()) return std::max(0, (p.x - 4 + kWide / 2) / kWide);
        return std::max(0, (p.y - 4 + kCell / 2) / kCell);
    }

    void paint(juce::Graphics& g) override {
        const auto& t = Theme::current();
        g.setColour(t.header);
        g.fillRect(getLocalBounds());
        g.setColour(t.border);
        if (name_ == "left") g.drawVerticalLine(getWidth() - 1, 0.0f, static_cast<float>(getHeight()));
        else if (name_ == "right") g.drawVerticalLine(0, 0.0f, static_cast<float>(getHeight()));
        else g.drawHorizontalLine(0, 0.0f, static_cast<float>(getWidth()));
        const auto list = ids();
        const auto* r = owner_.region(name_);
        const auto active = r && r->open ? owner_.activeShown(*r) : std::string();
        for (int i = 0; i < static_cast<int>(list.size()); ++i) {
            const auto& id = list[static_cast<size_t>(i)];
            auto c = cell(i);
            const bool on = id == active;
            const bool hot = id == hover_ || id == dragging_;
            if (on || hot) {
                g.setColour(on ? t.accent.withAlpha(0.18f) : t.text.withAlpha(0.06f));
                g.fillRoundedRectangle(c.reduced(4, 2).toFloat(), 5.0f);
            }
            if (on) {
                g.setColour(t.accent);
                if (horizontal()) g.fillRect(c.getX() + 8, 0, c.getWidth() - 16, 3);
                else g.fillRect(name_ == "left" ? 0 : getWidth() - 3, c.getY() + 6, 3, c.getHeight() - 12);
            }
            g.setColour(on ? t.text : hot ? t.text.withAlpha(0.9f) : t.textDim);
            if (horizontal()) {
                auto inner = c.reduced(10, 0);
                drawIcon(g, id, inner.removeFromLeft(18).withSizeKeepingCentre(18, 18).toFloat());
                inner.removeFromLeft(6);
                g.setFont(t.font(t.fontSize, on));
                g.drawText(owner_.titleOf(id), inner, juce::Justification::centredLeft, true);
            } else {
                drawIcon(g, id, c.withSizeKeepingCentre(22, 22).toFloat());
            }
        }
        // Where a dragged icon lands.
        if (dropIndex_ >= 0) {
            g.setColour(t.accent);
            if (horizontal()) g.fillRect(4 + dropIndex_ * kWide - 1, 4, 2, getHeight() - 8);
            else g.fillRect(4, 4 + dropIndex_ * kCell - 1, getWidth() - 8, 2);
        }
    }

    void drawIcon(juce::Graphics& g, const std::string& id, juce::Rectangle<float> box) const { owner_.drawViewIcon(g, id, box); }

    juce::String getTooltip() override {
        const auto list = ids();
        const auto pos = getMouseXYRelative();
        for (int i = 0; i < static_cast<int>(list.size()); ++i)
            if (cell(i).contains(pos)) {
                const auto& id = list[static_cast<size_t>(i)];
                auto tip = owner_.titleOf(id);
                if (owner_.shortcutFor)
                    if (const auto key = owner_.shortcutFor(id); key.isNotEmpty()) tip << "  (" << key << ")";
                return tip;
            }
        return list.empty() ? juce::String("Views moved here show here (right-click a tab > Move to)")
                            : juce::String();
    }

    std::string idAt(juce::Point<int> p) const {
        const auto list = ids();
        for (int i = 0; i < static_cast<int>(list.size()); ++i)
            if (cell(i).contains(p)) return list[static_cast<size_t>(i)];
        return {};
    }

    void mouseMove(const juce::MouseEvent& e) override { setHover(idAt(e.getPosition())); }
    void mouseExit(const juce::MouseEvent&) override { setHover({}); }

    void mouseDown(const juce::MouseEvent& e) override {
        pressed_ = idAt(e.getPosition());
        if (!pressed_.empty() && e.mods.isPopupMenu())
            owner_.viewMenu(pressed_).showMenuAsync(juce::PopupMenu::Options().withMousePosition());
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (pressed_.empty() || e.mods.isPopupMenu() || owner_.locked_ || e.getDistanceFromDragStart() < 6) return;
        dragging_ = pressed_;
        // Over which strip is the pointer now?
        const auto at = e.getEventRelativeTo(&owner_).getPosition();
        for (auto& [name, strip] : owner_.strips_) {
            if (!strip->isVisible()) continue;  // the bottom strip hides while the dock shows its own tabs
            const auto local = at - strip->getPosition();
            const auto zone = strip->horizontal() ? strip->getLocalBounds().expanded(0, 16)
                                                  : strip->getLocalBounds().expanded(24, 0);
            strip->setDropIndex(zone.contains(local)
                                    ? std::min(strip->indexAt(local), static_cast<int>(strip->ids().size()))
                                    : -1);
        }
        repaint();
    }

    void mouseUp(const juce::MouseEvent& e) override {
        const auto id = pressed_;
        pressed_.clear();
        if (!dragging_.empty()) {
            dragging_.clear();
            for (auto& [name, strip] : owner_.strips_) {
                const int index = strip->dropIndex_;
                strip->setDropIndex(-1);
                if (index >= 0) {
                    owner_.moveViewTo(id, name, index);
                    break;
                }
            }
            repaint();
            return;
        }
        if (id.empty() || e.mods.isPopupMenu() || idAt(e.getPosition()) != id) return;
        if (owner_.isShowing(id)) owner_.closeRegion(name_);
        else owner_.showView(id);
    }

    void setDropIndex(int i) {
        if (dropIndex_ == i) return;
        dropIndex_ = i;
        repaint();
    }

private:
    void setHover(const std::string& id) {
        if (hover_ == id) return;
        hover_ = id;
        repaint();
    }

    Workbench& owner_;
    std::string name_;
    std::string hover_, pressed_, dragging_;
    int dropIndex_ = -1;
};

// ------------------------------------------------------------------ modal

// The modal: a dimmed window with one panel in the middle. It can't be
// dragged; the X, Escape, Cmd-W or a click outside close it.
class Workbench::Modal final : public juce::Component {
public:
    Modal(Workbench& owner, const juce::String& title, juce::Component& content, int w, int h, std::function<void()> onClosed)
        : owner_(owner), title_(title), content_(content), w_(w), h_(h), onClosed_(std::move(onClosed)) {
        setWantsKeyboardFocus(true);
        addAndMakeVisible(content_);
        close_.onClick = [this] { owner_.closeModal(); };
        addAndMakeVisible(close_);
    }
    ~Modal() override {
        if (content_.getParentComponent() == this) removeChildComponent(&content_);
        if (onClosed_) onClosed_();
    }

    juce::Rectangle<int> card() const {
        const auto area = getLocalBounds().reduced(24);
        return juce::Rectangle<int>(std::min(w_, area.getWidth()), std::min(h_, area.getHeight())).withCentre(area.getCentre());
    }

    void paint(juce::Graphics& g) override {
        const auto& t = Theme::current();
        g.fillAll(juce::Colours::black.withAlpha(0.45f));
        const auto c = card().toFloat();
        juce::DropShadow(juce::Colours::black.withAlpha(0.5f), 24, {0, 6}).drawForRectangle(g, card());
        g.setColour(t.window);
        g.fillRoundedRectangle(c, t.radius);
        auto bar = c.withHeight(static_cast<float>(kBarHeight + 8));
        g.setColour(t.header);
        g.fillRoundedRectangle(bar, t.radius);
        g.fillRect(bar.withTop(bar.getCentreY()));
        g.setColour(t.text);
        g.setFont(t.font(t.fontSize + 1.0f, true));
        g.drawText(title_, bar.reduced(14, 0), juce::Justification::centredLeft);
        g.setColour(t.border);
        g.drawRoundedRectangle(c.reduced(0.5f), t.radius, 1.0f);
    }

    void resized() override {
        auto c = card();
        auto bar = c.removeFromTop(kBarHeight + 8);
        close_.setBounds(bar.removeFromRight(kBarHeight + 8).reduced(5));
        content_.setBounds(c.reduced(1));
    }

    void mouseDown(const juce::MouseEvent& e) override {
        if (!card().contains(e.getPosition())) owner_.closeModal();
    }

    bool keyPressed(const juce::KeyPress& key) override {
        if (key == juce::KeyPress::escapeKey || key == juce::KeyPress('w', juce::ModifierKeys::commandModifier, 0)) {
            owner_.closeModal();
            return true;
        }
        return false;
    }

    juce::Component& content() { return content_; }

private:
    Workbench& owner_;
    juce::String title_;
    juce::Component& content_;
    int w_, h_;
    std::function<void()> onClosed_;
    IconButton close_{"close", "Close (Escape)"};
};

// ------------------------------------------------------------------ workbench

Workbench::Workbench() {
    for (const auto& name : {"left", "right", "bottom"}) {
        Region r;
        r.name = name;
        r.size = r.name == "bottom" ? 360 : r.name == "right" ? 340 : 300;
        regions_[name] = r;
        docks_[name] = std::make_unique<Dock>(*this, name);
        addChildComponent(*docks_[name]);
    }
    for (const auto& name : {"left", "right", "bottom"}) {
        strips_[name] = std::make_unique<Strip>(*this, name);
        addAndMakeVisible(*strips_[name]);
    }
}

Workbench::~Workbench() {
    modal_.reset();
    floating_.clear();
    docks_.clear();
    strips_.clear();
}

const std::vector<std::pair<std::string, juce::String>>& Workbench::places() {
    static const std::vector<std::pair<std::string, juce::String>> p = {
        {"left", "Left rail"}, {"right", "Right rail"}, {"bottom", "Bottom dock"}, {"floating", "Floating panel"}};
    return p;
}

void Workbench::setHeader(juce::Component* header, std::function<int()> height) {
    header_ = header;
    headerHeight_ = std::move(height);
    if (header_) addAndMakeVisible(header_);
    resized();
}

void Workbench::setCentre(juce::Component* centre) {
    centre_ = centre;
    if (centre_) addAndMakeVisible(centre_);
    resized();
}

// ---------------------------------------------------------------- views

void Workbench::registerView(ViewSpec spec) {
    const auto id = spec.id;
    const auto where = spec.defaultRegion;
    auto it = std::find_if(specs_.begin(), specs_.end(), [&](const ViewSpec& s) { return s.id == id; });
    if (it != specs_.end()) {
        if (auto m = made_.find(id); m != made_.end()) {
            m->second->setVisible(false);
            made_.erase(m);
        }
        *it = std::move(spec);
    } else {
        specs_.push_back(std::move(spec));
    }
    // A view the layout doesn't mention goes where it asks to, closed.
    if (placeOf(id).empty()) {
        if (where == "floating") {
            floating_[id].open = false;
        } else {
            auto* r = region(where);
            if (!r) r = region("bottom");
            r->views.push_back(id);
            if (r->active.empty()) r->active = id;
        }
    }
    resized();
}

void Workbench::unregisterView(const std::string& id) {
    if (auto f = floating_.find(id); f != floating_.end()) f->second.panel.reset();
    if (auto m = made_.find(id); m != made_.end()) {
        if (auto* p = m->second->getParentComponent()) p->removeChildComponent(m->second);
        made_.erase(m);
    }
    specs_.erase(std::remove_if(specs_.begin(), specs_.end(), [&](const ViewSpec& s) { return s.id == id; }), specs_.end());
    // Its place in the layout stays, so it comes back there if it returns.
    resized();
}

const ViewSpec* Workbench::view(const std::string& id) const {
    for (const auto& s : specs_)
        if (s.id == id) return &s;
    return nullptr;
}

std::vector<std::string> Workbench::viewIds() const {
    std::vector<std::string> out;
    for (const auto& s : specs_) out.push_back(s.id);
    return out;
}

juce::Component* Workbench::content(const std::string& id) {
    if (auto m = made_.find(id); m != made_.end()) return m->second;
    const auto* s = view(id);
    if (!s || !s->component) return nullptr;
    auto* c = s->component();
    if (c) made_[id] = c;
    return c;
}

juce::String Workbench::titleOf(const std::string& id) const {
    const auto* s = view(id);
    if (!s) return juce::String(id);
    return s->titleNow ? s->titleNow() : s->title;
}

bool Workbench::availableNow(const std::string& id) const {
    const auto* s = view(id);
    return s && (!s->available || s->available());
}

void Workbench::drawViewIcon(juce::Graphics& g, const std::string& id, juce::Rectangle<float> box) const {
    const auto* s = view(id);
    const juce::String name = s ? s->icon : juce::String();
    auto p = name.isEmpty() ? juce::Path() : icon(name);
    if (!p.isEmpty()) {
        g.fillPath(p, juce::AffineTransform::scale(box.getWidth() / 24.0f).translated(box.getX(), box.getY()));
        return;
    }
    // No icon: the title's first letter in a rounded square.
    const auto title = titleOf(id).trim();
    g.drawRoundedRectangle(box.reduced(1.0f), 4.0f, 1.4f);
    g.setFont(Theme::current().font(box.getHeight() * 0.6f, true));
    g.drawText(title.substring(0, 1).toUpperCase(), box, juce::Justification::centred);
}

Workbench::Region* Workbench::region(const std::string& name) {
    auto it = regions_.find(name);
    return it == regions_.end() ? nullptr : &it->second;
}

const Workbench::Region* Workbench::region(const std::string& name) const {
    auto it = regions_.find(name);
    return it == regions_.end() ? nullptr : &it->second;
}

std::vector<std::string> Workbench::shownTabs(const Region& r) const {
    std::vector<std::string> out;
    for (const auto& id : r.views)
        if (availableNow(id)) out.push_back(id);
    return out;
}

std::string Workbench::activeShown(const Region& r) const {
    const auto tabs = shownTabs(r);
    if (tabs.empty()) return {};
    return std::find(tabs.begin(), tabs.end(), r.active) != tabs.end() ? r.active : tabs.front();
}

std::string Workbench::placeOf(const std::string& id) const {
    for (const auto& [name, r] : regions_)
        if (std::find(r.views.begin(), r.views.end(), id) != r.views.end()) return name;
    if (floating_.count(id)) return "floating";
    return {};
}

bool Workbench::regionShowing(const std::string& name) const {
    const auto* r = region(name);
    return r && r->open && !activeShown(*r).empty();
}

bool Workbench::isShowing(const std::string& id) const {
    if (!availableNow(id)) return false;
    const auto where = placeOf(id);
    if (where == "floating") return floating_.at(id).open;
    const auto* r = region(where);
    return r && r->open && activeShown(*r) == id;
}

void Workbench::unplace(const std::string& id) {
    for (auto& [name, r] : regions_) {
        r.views.erase(std::remove(r.views.begin(), r.views.end(), id), r.views.end());
        if (r.active == id) r.active = r.views.empty() ? std::string() : r.views.front();
    }
    if (auto f = floating_.find(id); f != floating_.end()) {
        f->second.panel.reset();
        floating_.erase(f);
    }
}

void Workbench::place(const std::string& id, const std::string& where) {
    juce::Rectangle<int> oldBounds;
    if (auto f = floating_.find(id); f != floating_.end()) oldBounds = f->second.bounds;
    unplace(id);
    if (where == "floating") {
        floating_[id].bounds = oldBounds;
        return;
    }
    if (auto* r = region(where)) {
        r->views.push_back(id);
        r->active = id;
    }
}

void Workbench::showView(const std::string& id) {
    if (!view(id)) return;
    const auto where = placeOf(id);
    if (where == "floating") {
        floating_[id].open = true;
    } else if (auto* r = region(where)) {
        r->active = id;
        r->open = true;
    }
    changed();
    if (auto f = floating_.find(id); f != floating_.end() && f->second.panel) f->second.panel->toFront(false);
}

void Workbench::hideView(const std::string& id) {
    const auto where = placeOf(id);
    if (where == "floating") {
        floating_[id].open = false;
    } else if (auto* r = region(where)) {
        if (activeShown(*r) == id) r->open = false;
    }
    changed();
}

void Workbench::toggleView(const std::string& id) {
    if (isShowing(id)) hideView(id);
    else showView(id);
}

void Workbench::moveView(const std::string& id, const std::string& where) {
    if (locked_ || !view(id) || placeOf(id) == where) return;
    place(id, where);
    showView(id);
}

void Workbench::moveViewTo(const std::string& id, const std::string& where, int index) {
    auto* r = region(where);
    if (locked_ || !view(id) || !r) return;
    // The index counts the icons showing; find the spot in the full tab order.
    const auto shown = shownTabs(*r);
    std::string before;
    for (int i = index; i < static_cast<int>(shown.size()); ++i)
        if (shown[static_cast<size_t>(i)] != id) {
            before = shown[static_cast<size_t>(i)];
            break;
        }
    const bool wasShowing = isShowing(id);
    const auto from = placeOf(id);
    if (from != where) {
        place(id, where);  // appends and makes it the active tab
        if (auto* old = region(from); old && wasShowing) old->open = false;
    } else {
        r->views.erase(std::remove(r->views.begin(), r->views.end(), id), r->views.end());
        r->views.push_back(id);
    }
    r->views.erase(std::remove(r->views.begin(), r->views.end(), id), r->views.end());
    auto at = before.empty() ? r->views.end() : std::find(r->views.begin(), r->views.end(), before);
    r->views.insert(at, id);
    if (from != where && wasShowing) showView(id);
    else changed();
}

void Workbench::closeRegion(const std::string& name) {
    if (auto* r = region(name); r && r->open) {
        r->open = false;
        changed();
    }
}

void Workbench::setLocked(bool locked) {
    locked_ = locked;
    for (auto& [id, f] : floating_)
        if (f.panel) f.panel->setMovable(!locked);
    refresh();
}

void Workbench::refresh() {
    for (auto& [id, f] : floating_)
        if (f.panel) f.panel->setTitle(titleOf(id));
    resized();
}

juce::PopupMenu Workbench::viewMenu(const std::string& id) {
    juce::PopupMenu m;
    const bool shown = isShowing(id);
    m.addItem(shown ? "Hide " + titleOf(id) : "Show " + titleOf(id), availableNow(id),
              false, [safe = juce::Component::SafePointer<Workbench>(this), id] {
                  if (safe) safe->toggleView(id);
              });
    m.addSeparator();
    m.addSectionHeader(locked_ ? "Move to (locked by show-safe)" : "Move to");
    const auto here = placeOf(id);
    for (const auto& [where, label] : places())
        m.addItem(label, !locked_, where == here, [safe = juce::Component::SafePointer<Workbench>(this), id, w = where] {
            if (safe) safe->moveView(id, w);
        });
    return m;
}

// ---------------------------------------------------------------- layout

void Workbench::setLayout(const json& layout) {
    if (!layout.is_object()) return;
    // Floating panels go first, so their contents can move into docks.
    for (auto& [id, f] : floating_) f.panel.reset();
    floating_.clear();
    // Empty every region first, so a view the layout puts in one region isn't
    // skipped as "already placed" in another that hasn't been read yet.
    for (auto& [name, r] : regions_) {
        r.views.clear();
        r.active.clear();
        r.open = false;
    }
    for (auto& [name, r] : regions_) {
        if (!layout.contains("regions") || !layout["regions"].contains(name)) continue;
        const auto& j = layout["regions"][name];
        r.open = j.value("open", false);
        r.size = j.value("size", r.size);
        if (j.contains("views") && j["views"].is_array())
            for (const auto& v : j["views"])
                if (v.is_string() && placeOf(v.get<std::string>()).empty()) r.views.push_back(v.get<std::string>());
        r.active = j.value("active", std::string());
    }
    if (layout.contains("floating") && layout["floating"].is_array())
        for (const auto& f : layout["floating"]) {
            if (!f.is_object() || !f.contains("view") || !f["view"].is_string()) continue;
            const auto id = f["view"].get<std::string>();
            if (!placeOf(id).empty()) continue;
            auto& fl = floating_[id];
            fl.open = f.value("open", false);
            fl.bounds = {f.value("x", 0), f.value("y", 0), f.value("w", 0), f.value("h", 0)};
        }
    extra_ = layout;
    extra_.erase("regions");
    extra_.erase("floating");
    // Registered views the layout doesn't mention go to their default place.
    for (const auto& s : specs_)
        if (placeOf(s.id).empty()) {
            if (s.defaultRegion == "floating") {
                floating_[s.id].open = false;
            } else if (auto* r = region(s.defaultRegion)) {
                r->views.push_back(s.id);
                if (r->active.empty()) r->active = s.id;
            }
        }
    resized();
}

json Workbench::layout() const {
    json out = extra_.is_object() ? extra_ : json::object();
    json rs = json::object();
    for (const auto& [name, r] : regions_)
        rs[name] = {{"open", r.open}, {"size", r.size}, {"views", r.views}, {"active", r.active}};
    out["regions"] = rs;
    json fl = json::array();
    for (const auto& [id, f] : floating_) {
        json j = {{"view", id}, {"open", f.open}};
        const auto b = f.panel ? f.panel->getBounds() : f.bounds;
        if (b.getWidth() > 0 && b.getHeight() > 0) {
            j["x"] = b.getX();
            j["y"] = b.getY();
            j["w"] = b.getWidth();
            j["h"] = b.getHeight();
        }
        fl.push_back(j);
    }
    out["floating"] = fl;
    return out;
}

json Workbench::layoutPart(const std::string& key) const {
    return extra_.is_object() && extra_.contains(key) ? extra_[key] : json();
}

void Workbench::setLayoutPart(const std::string& key, const json& value) {
    if (!extra_.is_object()) extra_ = json::object();
    extra_[key] = value;
}

void Workbench::changed() {
    resized();
    if (onLayoutChanged) onLayoutChanged();
}

int Workbench::clampSize(const std::string& name, int size) const {
    if (name == "bottom") return juce::jlimit(120, std::max(120, getHeight() - 220), size);
    return juce::jlimit(160, std::max(160, getWidth() / 2), size);
}

// ---------------------------------------------------------------- arranging

void Workbench::paint(juce::Graphics& g) { g.fillAll(Theme::current().window); }

void Workbench::resized() {
    auto r = getLocalBounds();
    if (header_) header_->setBounds(r.removeFromTop(headerHeight_ ? headerHeight_() : 40));
    strips_["left"]->setBounds(r.removeFromLeft(kStripWidth));
    strips_["right"]->setBounds(r.removeFromRight(kStripWidth));
    r = r.withTrimmedLeft(kMargin).withTrimmedRight(kMargin).withTrimmedBottom(kMargin);

    std::set<juce::Component*> shown;
    auto dockFor = [&](const std::string& name, juce::Rectangle<int> bounds) {
        auto& dock = *docks_[name];
        const auto* reg = region(name);
        const auto id = reg->open ? activeShown(*reg) : std::string();
        auto* c = id.empty() ? nullptr : content(id);
        dock.setVisible(c != nullptr);
        if (!c) {
            dock.show(nullptr);
            return false;
        }
        dock.setBounds(bounds);
        dock.show(c);
        shown.insert(c);
        return true;
    };
    // The rails run the full height; the bottom dock sits under the centre.
    const auto& left = regions_["left"];
    const auto& right = regions_["right"];
    const auto& bottom = regions_["bottom"];
    if (regionShowing("left")) {
        auto b = r.removeFromLeft(clampSize("left", left.size));
        dockFor("left", b);
        r.removeFromLeft(kGap);
    } else {
        dockFor("left", {});
    }
    if (regionShowing("right")) {
        auto b = r.removeFromRight(clampSize("right", right.size));
        dockFor("right", b);
        r.removeFromRight(kGap);
    } else {
        dockFor("right", {});
    }
    // The bottom strip only while the dock is closed: open, its own tab row
    // (with the same icons) does the job, so the views don't show twice.
    const bool bottomOpen = regionShowing("bottom");
    strips_["bottom"]->setVisible(!bottomOpen);
    if (!bottomOpen) {
        strips_["bottom"]->setBounds(r.removeFromBottom(kBottomStripHeight));
        r.removeFromBottom(kGap);
    }
    if (regionShowing("bottom")) {
        const int maxDock = std::max(80, r.getHeight() - 140);
        auto b = r.removeFromBottom(std::min(maxDock, bottom.size));
        dockFor("bottom", b);
        r.removeFromBottom(kGap);
    } else {
        dockFor("bottom", {});
    }
    if (centre_) centre_->setBounds(r);

    // Floating panels.
    for (auto& [id, f] : floating_) {
        const bool want = f.open && availableNow(id);
        auto* c = want ? content(id) : nullptr;
        if (!c) {
            if (f.panel) {
                f.bounds = f.panel->getBounds();
                f.panel.reset();
            }
            continue;
        }
        if (!f.panel) {
            f.panel = std::make_unique<FloatingPanel>(titleOf(id), *c);
            f.panel->onClose = [safe = juce::Component::SafePointer<Workbench>(this), id = id] {
                juce::MessageManager::callAsync([safe, id] {
                    if (safe) safe->hideView(id);
                });
            };
            f.panel->onMenu = [safe = juce::Component::SafePointer<Workbench>(this), id = id] {
                if (!safe) return;
                auto& panel = *safe->floating_[id].panel;
                safe->viewMenu(id).showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&panel));
            };
            f.panel->onBoundsChanged = [safe = juce::Component::SafePointer<Workbench>(this), id = id] {
                if (!safe) return;
                auto& fl = safe->floating_[id];
                if (fl.panel) fl.bounds = fl.panel->getBounds();
                if (safe->onLayoutChanged) safe->onLayoutChanged();
            };
            f.panel->setMovable(!locked_);
            addAndMakeVisible(*f.panel);
            c->setVisible(true);
            if (f.bounds.getWidth() < 240 || f.bounds.getHeight() < 120)
                f.bounds = juce::Rectangle<int>(std::max(0, getWidth() - 640), std::max(0, getHeight() - 320), 620, 280);
            f.panel->setBounds(f.bounds);
            f.panel->resized();
        }
        f.panel->keepInside();
        f.panel->toFront(false);
        shown.insert(c);
    }

    for (auto& [id, c] : made_)
        if (!shown.count(c)) c->setVisible(false);

    if (modal_) {
        modal_->setBounds(getLocalBounds());
        modal_->toFront(false);
    }
    for (auto& [name, d] : docks_) d->repaint();
    for (auto& [name, st] : strips_) st->repaint();
}

bool Workbench::keyPressed(const juce::KeyPress& key) {
    if (key == juce::KeyPress::escapeKey && modal_) {
        closeModal();
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- modal

void Workbench::showModal(const juce::String& title, juce::Component& content, int width, int height,
                          std::function<void()> onClosed) {
    if (modal_ && &modal_->content() == &content) {
        modal_->toFront(true);
        return;
    }
    closeModal();
    modal_ = std::make_unique<Modal>(*this, title, content, width, height, std::move(onClosed));
    addAndMakeVisible(*modal_);
    modal_->setBounds(getLocalBounds());
    modal_->toFront(true);
    modal_->grabKeyboardFocus();
}

void Workbench::closeModal(bool now) {
    if (!modal_) return;
    if (now) {
        modal_.reset();
        return;
    }
    // Destroyed after this call returns: the close button that called it is inside.
    auto* m = modal_.release();
    m->setVisible(false);
    juce::MessageManager::callAsync([m] { delete m; });
}

}  // namespace signalbox::app
