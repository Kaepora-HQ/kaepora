// BFEVFL version 4, the game's event flows: a flowchart as its actors, events and entry points. A flowchart the game
// holds, read and written back, gives the bytes it was read from. The other kind of event flow, a timeline, is refused,
// as the patcher changes none, and so is a file the model cannot hold.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace bfevfl {

// The index an action's, a join's or a sub-flow call's next holds to end its branch. No other event index of the game's
// flowcharts holds it.
constexpr uint16_t NoEvent = 0xFFFF;

enum class ValueType : uint8_t { Argument = 0, Int = 2, Bool = 3, Float = 4, String = 5, FloatArray = 9, Actor = 12 };

// The name of a value the caller of an entry point passes.
struct Argument {
    std::string name;
};

struct ActorName {
    std::string name;
    std::string subName;
};

// The seven kinds of value the game's flowcharts give a parameter.
using Value = std::variant<Argument, int32_t, bool, float, std::string, std::vector<float>, ActorName>;

struct Param {
    std::string key;
    Value value;
};

struct Actor {
    std::string name;
    std::string subName;
    std::string argumentName;
    std::vector<std::string> actions;
    std::vector<std::string> queries;
    std::vector<Param> params; // empty for none, as no flowchart of the game holds an empty container
    uint16_t entryPoint;       // two fields the patcher keeps as the file holds them
    uint16_t clips;
};

enum class EventType : uint8_t { Action, Switch, Fork, Join, Subflow, SubflowSwitch, Return };

struct Case {
    uint32_t value;
    uint16_t event;
};

struct Event {
    std::string name;
    EventType type;
    uint16_t next = NoEvent; // an action, a join or a sub-flow call: the event after it
    uint16_t actor = 0;      // an action or a switch: the actor, and the index of its action or query
    uint16_t verb = 0;
    std::vector<Param> params;   // an action, a switch, a sub-flow call or a sub-flow switch, as for an actor
    std::vector<Case> cases;     // a switch or a sub-flow switch
    std::vector<uint16_t> forks; // a fork: the branches it starts, and the join they meet at
    uint16_t join = NoEvent;
    std::string flowchart; // a sub-flow call or a sub-flow switch: the flow it calls, empty for its own, and the entry
    std::string entry;
    uint32_t value = 0; // a return
};

// A variable of an entry point: an integer or a Boolean, the only kinds the game's flowcharts give one.
struct Variable {
    std::string name;
    ValueType type;
    int32_t value;
};

struct Entry {
    std::string name;
    uint16_t main;
    std::vector<Variable> variables;
};

struct Flowchart {
    std::string name; // the file's and the flowchart's, which the game's files keep equal
    std::vector<Actor> actors;
    std::vector<Event> events;
    std::vector<Entry> entries;
};

// Throws when the file is a timeline, or holds anything the model does not: more than its one flowchart, a value of a
// type or count no flowchart of the game holds, an empty container, a variable other than one integer or one Boolean,
// or an index outside its table.
Flowchart Parse(std::string_view data);

// Lays the file out as the game's own flowcharts are. Each entry point lists the sub-flow calls and sub-flow switches
// its main event reaches, in the order of the game's files. That walk follows each next and takes a switch's cases and
// a fork's branches in turn, each to its end, before it goes on from the fork's join. It does not go into the entries
// they call.
std::string Write(const Flowchart& flowchart);

// The entry point with the name. Throws when the flowchart has none.
const Entry& EntryNamed(const Flowchart& flowchart, std::string_view name);
Entry& EntryNamed(Flowchart& flowchart, std::string_view name);

// The index of the event with the name. Throws when the flowchart has none.
uint16_t EventIndex(const Flowchart& flowchart, std::string_view name);

// The index of the actor with the name and no sub-name. Throws when the flowchart declares none.
uint16_t ActorNamed(const Flowchart& flowchart, std::string_view name);

// The index of the name among an actor's actions or queries, added after them when they hold none.
uint16_t Verb(std::vector<std::string>& verbs, std::string_view name);

// The value of the event's parameter under the key. Throws when the event has none.
const Value& ParamValue(const Event& event, std::string_view key);
Value& ParamValue(Event& event, std::string_view key);

// Sets the string parameter of the named event to the value. Returns whether it changed. Throws, saying what is
// missing, when the flowchart has no such event or parameter, or the parameter holds no string.
bool SetString(Flowchart& flowchart, std::string_view event, std::string_view param, std::string_view value);

// Sets the integer parameter of the named event to the value. Returns whether it changed. Throws, saying what is
// missing, when the flowchart has no such event or parameter, or the parameter holds no integer.
bool SetInt(Flowchart& flowchart, std::string_view event, std::string_view param, int32_t value);

// Sends the named event on to the next one: an action, a join or a sub-flow call goes there when it ends, and a switch
// goes there on every case. With none, an action, a join or a sub-flow call ends its branch. Returns whether it
// changed. Throws, saying what is wrong, when the flowchart has no event of either name, the first is a fork or a
// return, or a switch is given none, as no case of a switch in the game's flows ends its branch.
bool SetNext(Flowchart& flowchart, std::string_view event, std::optional<std::string_view> next);

// Starts the named entry point at the event. Returns whether it changed. Throws, saying what is missing, when the
// flowchart has no entry point or event of that name.
bool SetEntry(Flowchart& flowchart, std::string_view entry, std::string_view event);

// Renames the actor of that name, which the flowchart makes by its name, so that it makes the actor of the new name in
// its place, under the same sub-name, and returns its index. Throws, saying what is wrong, when the flowchart has no
// actor of that name or more than one, or already has an actor of the new name and that sub-name.
uint16_t RenameActor(Flowchart& flowchart, std::string_view actor, std::string_view name);

// Adds the event under the name EventN, N one past the highest such number the flowchart's events have, and returns
// its index.
uint16_t Append(Flowchart& flowchart, Event event);

// Adds the question of the flowchart's GameDataActor whether the Bool flag is set, which goes to yes when it is and to
// no when not, and returns its index.
uint16_t AskFlag(Flowchart& flowchart, std::string_view flag, uint16_t yes, uint16_t no);

// Adds the action of the flowchart's GameDataActor that sets the Bool flag and goes on to next, and returns its index.
uint16_t SetFlag(Flowchart& flowchart, std::string_view flag, uint16_t next);

// Adds the question of the flowchart's GameDataActor whether the String64 holds the text, which goes to yes when it
// does and to no when not, and returns its index.
uint16_t AskText(Flowchart& flowchart, std::string_view name, std::string_view text, uint16_t yes, uint16_t no);

// Adds the action of the flowchart's GameDataActor that adds the value to the Int and goes on to next, and returns its
// index.
uint16_t AddToInt(Flowchart& flowchart, std::string_view name, int32_t value, uint16_t next);

// Adds the action of the flowchart's GameDataActor that copies one Int into another and goes on to next, and returns
// its index.
uint16_t CopyInt(Flowchart& flowchart, std::string_view from, std::string_view to, uint16_t next);

// The events the event reaches in its flowchart, itself first, in the order a walk breadth first meets them: an
// event's next, or a fork's join, then its cases, then its forks. It does not go into the entry points calls call.
std::vector<uint16_t> Reached(const Flowchart& flowchart, uint16_t first);

} // namespace bfevfl
