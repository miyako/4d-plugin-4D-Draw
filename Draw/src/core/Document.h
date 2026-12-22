// Document state, transactions and undo. No SDK, ImGui or Skia types.
#pragma once
#include "Live.h"
#include "Object.h"
#include <functional>
#include <map>
#include <string_view>
#include <unordered_map>

namespace dr {

struct Resource { std::string mime; double width = 0, height = 0; std::shared_ptr<const Bytes> bytes; };
struct Ruler {
    std::int32_t baseUnit = 1, scaleUnit = 1, divisions = 8;
    double baseValue = 1, scaleValue = 1, grid = 0.125;   // grid in scale units
    bool linesThroughObjects = false, fractions = false, snap = false;
    double pointsPerBase() const;                         // 72, 72/2.54 or 1
    double baseToScale(double v) const { return v * scaleValue / baseValue; }
    double scaleToBase(double v) const { return v * baseValue / scaleValue; }
};
struct Preferences {
    bool leftToRight = true, openAsObjects = false, lockAlerts = true, autoScroll = true;
    bool variableFrame = true, confirm = true;
    std::int32_t saveMethod = 0;                          // 0 both, 1 picture, 2 data
};
struct Page { double paperWidth = 0, paperHeight = 0, left = 0, top = 0, right = 0, bottom = 0; bool landscape = false; };
struct Defaults {
    std::string name;
    std::int32_t refnum = 0;
    Fill fill;
    Line line;
    double cornerRadius = 18;
    Endmarks endmarks;
    TextStyle textStyle;
    Justify justify = Justify::left;
    bool fixedFrame = false, expandUp = false;
};
struct Settings {
    double width = 540, height = 720;
    Page page;
    Point origin;
    Ruler ruler;
    std::uint32_t display = 0xFF0, coordinatePanel = 255;
    bool drawFromCenter = false, showValues = false;
    Preferences preferences;
    Defaults defaults;
};

// A cheap immutable copy: objects and resources are shared, not duplicated.
struct Snapshot {
    Settings settings;
    std::vector<ObjectPtr> objects;                       // back to front
    std::map<std::string, Resource> resources;
    ObjectId nextId = 1;
    std::shared_ptr<const LiveData> live;                 // rows of DR SET DATA; never saved, outside undo
    bool showData = true;                                 // the area option
    const LiveData* data() const { return showData ? live.get() : nullptr; }
};

enum class Conjunction : std::int32_t { only = 0, unite = 1, intersect = 2, subtract = 3 };

class Document {
public:
    const Snapshot& state() const { return state_; }
    const std::vector<ObjectId>& selection() const { return selection_; }
    std::uint64_t revision() const { return revision_; }

    // Scope resolution (Specification, "Scope"). Never returns an empty list with Err::ok.
    Result<std::vector<ObjectId>> resolve(std::int32_t scope) const;
    Result<std::vector<ObjectId>> children(std::int32_t scope) const;    // -1, 0 or a group
    ObjectPtr find(ObjectId) const;                                       // searches groups

    // One transaction is one undo step. A nested call joins the outer one. If fn returns an
    // error, or throws, the document is exactly as before.
    Err transact(std::string_view label, const std::function<Err(Document&)>& fn);

    // Mutators: valid only inside transact().
    ObjectId add(Object);                                                 // assigns the ID
    Err replace(ObjectId, Object);
    Err remove(ObjectId);
    Err reorder(std::vector<ObjectId> backToFront);
    void setSettings(Settings);
    void insert(ObjectPtr, std::size_t index);                            // keeps the object's ID
    ObjectId newId();                                                     // IDs of group members
    std::string addResource(Resource);                                    // key = SHA-256

    void select(std::vector<ObjectId>);                                   // not undoable
    bool undo();
    bool redo();
    void clearHistory();

    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    std::string undoLabel() const { return undo_.empty() ? std::string() : undo_.back().label; }
    void setUndoLevels(int);
    void breakTyping() { mergeLabel_.clear(); }                           // the next step is a new one
    // Joins this step to the previous one when both have the same non-empty label (typing).
    Err transactMerging(std::string_view label, const std::function<Err(Document&)>& fn);
    // Evaluated values: outside undo and never saved. fn sees every object that holds references
    // and returns true when it changed the copy it was given.
    bool refresh(const std::function<bool(Object&)>& fn);
    std::string keepResource(Resource);                                   // for evaluated pictures: outside undo
    std::uint32_t locks(ObjectId) const;                                  // own locks and those of its groups
    ObjectId topLevel(ObjectId) const;                                    // 0 when it does not exist
    std::size_t indexOf(ObjectId topLevel) const;
    bool modified() const { return revision_ != saved_; }
    void markSaved() { saved_ = revision_; }

    Bytes serialize() const;                                              // UTF-8 JSON
    static Result<Snapshot> parse(const Bytes&);                          // 52, 53 or 54
    void load(Snapshot);                                  // keeps the rows of live data
    void setLive(std::shared_ptr<const LiveData> rows, bool show);

private:
    // One reversible change. An undo step stores only what changed; objects are shared.
    struct Change {
        enum Kind { add, erase, change, order, settings, resource } kind;
        std::size_t index = 0;
        ObjectPtr before, after;
        std::vector<ObjectPtr> orderBefore, orderAfter;
        std::shared_ptr<const Settings> settingsBefore, settingsAfter;
        std::string key;
        Resource value;
    };
    struct Step { std::string label; std::vector<Change> changes; std::vector<ObjectId> selectionBefore, selectionAfter; };
    void record(Change);
    void applyChange(const Change&, bool forward);
    void prune();
    void settle(const std::vector<Change>&);              // connectors follow what changed
    void touch(const Change&);
    ObjectPtr findIn(const ObjectPtr&, ObjectId) const;

    Snapshot state_;
    std::vector<ObjectId> selection_;
    std::vector<Step> undo_, redo_;
    Step* open_ = nullptr;
    std::string mergeLabel_;
    std::size_t levels_ = 100;
    std::uint64_t revision_ = 0, saved_ = 0;
    int depth_ = 0;
    std::vector<ObjectId> links_;                         // every connector, when linksKnown_
    bool linksKnown_ = true;
    mutable std::unordered_map<ObjectId, std::size_t> hint_;              // object -> top-level index, checked on use
};

}  // namespace dr
