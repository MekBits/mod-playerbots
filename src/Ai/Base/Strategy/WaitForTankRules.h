/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_WAITFORTANKRULES_H
#define PLAYERBOTS_WAITFORTANKRULES_H

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string_view>
#include <utility>

// When a bot may start to do damage in a trash fight. The header has no engine types, so a test builds it alone.
namespace WaitForTank
{
inline constexpr uint32_t HOLD_MS = 1500;       // the tank has the pack for this long
inline constexpr uint32_t LIMIT_MS = 5000;      // longest wait, counted from the start
inline constexpr uint32_t NEVER_PAST_MS = 15000;
inline constexpr uint32_t ORDER_MS = 1000;  // an order on an idle mob that no tank has taken
inline constexpr float RUN_YD = 3.0f;       // a tank has moved when he is more than this from where he was ...
inline constexpr uint32_t RUN_WINDOW_MS = 1000;  // ... this long ago
inline constexpr uint32_t SAMPLE_GAP_MS = 100;   // a tank's position is kept this often
inline constexpr float JUMP_MIN_YD = 5.0f;       // a step this long and faster than JUMP_YD_PER_S is a teleport
inline constexpr float JUMP_YD_PER_S = 40.0f;

// Spells of a tank stance or aura. A real player in one of them counts as a tank in the wait.
inline constexpr uint32_t DEFENSIVE_STANCE = 71;
inline constexpr uint32_t BEAR_FORM = 5487;
inline constexpr uint32_t DIRE_BEAR_FORM = 9634;
inline constexpr uint32_t FROST_PRESENCE = 48263;
inline constexpr uint32_t RIGHTEOUS_FURY = 25780;

template <class HasAura>
bool HasTankAura(HasAura&& hasAura)
{
    return hasAura(DEFENSIVE_STANCE) || hasAura(BEAR_FORM) || hasAura(DIRE_BEAR_FORM) || hasAura(FROST_PRESENCE) ||
           hasAura(RIGHTEOUS_FURY);
}

enum class Release : uint8_t
{
    None,
    NotTrash,
    OwnVictim,
    NoTank,
    Danger,
    NoTankOnOrder,
    Held,
    Limit
};

inline char const* ReleaseName(Release release)
{
    switch (release)
    {
        case Release::NotTrash:
            return "not trash";
        case Release::OwnVictim:
            return "own victim";
        case Release::NoTank:
            return "no tank";
        case Release::Danger:
            return "danger";
        case Release::NoTankOnOrder:
            return "no tank on order";
        case Release::Held:
            return "held";
        case Release::Limit:
            return "limit";
        default:
            return "none";
    }
}

// Self casts, buffs and friendly dispels that harm nobody and that the dps hold reads as attacks: they never wait.
inline bool IsHarmlessSpell(std::string_view spell)
{
    static constexpr std::string_view HARMLESS[] = {
        "anti magic shell", "anti magic zone", "berserker rage", "blood tap", "devour magic cleanse", "dispersion",
        "escape artist", "every man for himself", "evocation", "focus magic", "horn of winter", "hymn of hope",
        "slice and dice", "soulshatter", "stoneform", "totemic recall", "will of the forsaken"};
    return std::find(std::begin(HARMLESS), std::end(HARMLESS), spell) != std::end(HARMLESS);
}

// Summons that bring a fighter and that the dps hold reads as buffs: they wait like damage.
inline bool IsFighterSummon(std::string_view spell)
{
    return spell == "army of the dead" || spell == "mirror image" || spell == "raise dead" ||
           spell == "summon water elemental";
}

// The map's instance strategy handles this boss itself, so the wait stays off for it. Entry 0 stands for an encounter
// whose boss is not seen yet: a release lasts the whole fight, so only a strategy that handles every boss may say yes.
inline bool HasOwnTactic(std::string_view strategy, uint32_t entry)
{
    // The vanilla strategies that leave some of their bosses to the default rules; any other handles all of its.
    static constexpr std::string_view PARTIAL[] = {"maraudon", "blackrockspire", "zulgurub", "aq20", "moltencore"};
    static constexpr std::pair<std::string_view, uint32_t> OWN[] = {
        {"blackrockspire", 10363},
        {"zulgurub", 11382}, {"zulgurub", 11380}, {"zulgurub", 14834},
        {"zulgurub", 14509}, {"zulgurub", 11347}, {"zulgurub", 11348},
        {"aq20", 15348}, {"aq20", 15340}, {"aq20", 15369}, {"aq20", 15339},
        {"moltencore", 12057}, {"moltencore", 12056}, {"moltencore", 12264}, {"moltencore", 11988},
        {"moltencore", 12018}};

    if (strategy.empty())
        return false;

    if (std::find(std::begin(PARTIAL), std::end(PARTIAL), strategy) == std::end(PARTIAL))
        return true;

    return std::find(std::begin(OWN), std::end(OWN), std::pair(strategy, entry)) != std::end(OWN);
}

struct Facts
{
    bool applies = true;         // an instance, a group, no clear running, no boss with its own tactic
    bool fight = false;          // a group member is in combat
    bool orderOnIdle = false;    // the bot has a target that is not in combat
    bool ownVictim = false;      // a mob has the bot as its victim
    bool tankNear = false;       // a living tank within reach of the bot
    bool mobOnTank = false;      // a mob has a tank as its victim
    bool danger = false;         // a mob in melee reach of its healer, or a member below the health limit
    bool tankSameTarget = false; // a tank has the bot's target
    bool tankRunning = false;    // a tank moves with his back to a mob on him that he does not control
    bool hold = false;           // all mobs are held and a tank has threat
    bool onTanks = false;        // every counted mob has a tank as its victim: the limit does not cut a hold on its way
};

// What the wait reads of one mob in combat with the group.
struct Mob
{
    bool hasVictim = false;
    bool controlled = false;  // polymorphed or under a breakable control aura: left out
    bool onTank = false;      // its victim is a tank
    bool arrived = false;     // within reach of the tank, or standing still as a caster does
    bool tankThreat = false;  // the tank has threat on it
};

// The mobs of a fight, added one by one. A controlled mob and one without a victim count neither for the hold nor
// for the limit's guard (R2.1, R5).
struct Pack
{
    uint32_t counted = 0;
    bool allHeld = true;
    bool allOnTanks = true;
    bool tankThreat = false;

    void Add(Mob const& mob)
    {
        if (mob.controlled || !mob.hasVictim)
            return;

        ++counted;
        allHeld = allHeld && mob.onTank && mob.arrived;
        allOnTanks = allOnTanks && mob.onTank;
        tankThreat = tankThreat || (mob.onTank && mob.tankThreat);
    }

    bool Hold() const { return counted > 0 && allHeld && tankThreat; }
    bool OnTanks() const { return counted > 0 && allOnTanks; }
};

inline constexpr float CONTROL_LEAD = 2.0f;  // a tank's threat against the highest of anyone who is not a tank

// A moving tank has a mob that has him as victim: it keeps up, and his threat on it is real and well ahead. A taunt
// alone only lifts him level with the highest.
inline bool HasControl(bool keepsUp, float tankThreat, float otherThreat)
{
    return keepsUp && tankThreat > 0.0f && tankThreat >= CONTROL_LEAD * otherThreat;
}

// One tank and the mobs that have him as victim. He runs (R2.3) when he has moved and one of them, neither crowd
// controlled nor in his control, is outside his front half-circle: what the core's HasInArc(M_PI) reads.
struct TankRun
{
    bool turned = false;

    // A mob at (dx, dy) from the tank, who looks along `facing`.
    void Add(float facing, float dx, float dy, bool crowdControlled, bool inControl)
    {
        turned = turned || (!crowdControlled && !inControl && std::cos(facing) * dx + std::sin(facing) * dy < 0.0f);
    }

    bool Runs(bool moved) const { return moved && turned; }
};

// Where one tank was. Moved: more than RUN_YD from where he was RUN_WINDOW_MS ago, read from the sample nearest to
// that time (the line between the two around it when ticks are sparse), never scaled by the sample's age. Only
// the ground position counts, so a fall straight down is not moving, and a teleport restarts the trail.
class Trail
{
public:
    bool Running(uint32_t now, float x, float y)
    {
        if (!_samples.empty())
        {
            Sample const& last = _samples.back();
            float const step = std::hypot(x - last.x, y - last.y);
            float const ms = static_cast<float>(std::max<uint32_t>(now - last.time, 1));
            if (step > JUMP_MIN_YD && step * 1000.0f / ms > JUMP_YD_PER_S)
                _samples.clear();
        }

        if (_samples.empty() || now - _samples.back().time >= SAMPLE_GAP_MS)
            _samples.push_back({now, x, y});

        while (_samples.size() > 1 && now - _samples[1].time >= RUN_WINDOW_MS)
            _samples.pop_front();

        float fromX = _samples.front().x;
        float fromY = _samples.front().y;
        uint32_t const age = now - _samples.front().time;
        if (age > RUN_WINDOW_MS && _samples.size() > 1)
        {
            Sample const& a = _samples[0];
            Sample const& b = _samples[1];
            float const t = static_cast<float>(age - RUN_WINDOW_MS) / static_cast<float>(b.time - a.time);
            fromX = a.x + (b.x - a.x) * t;
            fromY = a.y + (b.y - a.y) * t;
        }

        return std::hypot(x - fromX, y - fromY) > RUN_YD;
    }

private:
    struct Sample
    {
        uint32_t time;
        float x;
        float y;
    };

    std::deque<Sample> _samples;
};

// The group's fight: one clock and one set of releases for all of its bots.
struct Fight
{
    static inline std::atomic<uint32_t> count{0};  // ids are unique, so a bot never takes a later fight for its own

    uint32_t id = 0;  // 0: no fight
    uint32_t start = 0;
    bool holding = false;
    uint32_t holdSince = 0;
    Release released = Release::None;  // for every bot of the group

    bool On() const { return id != 0; }

    // Reads the group's facts; a bot's own facts are not looked at. Elapsed times use unsigned subtraction, so a
    // wrap of the millisecond clock is safe.
    void Step(Facts const& facts, uint32_t now)
    {
        if (!facts.fight)
        {
            *this = Fight();
            return;
        }

        if (!id)
        {
            id = ++count;
            start = now;
        }

        if (released != Release::None)
            return;

        if (!facts.applies)
            released = Release::NotTrash;
        else if (facts.danger)
            released = Release::Danger;

        if (released != Release::None)
            return;

        // A running tank only keeps the hold from completing.
        if (facts.hold && !facts.tankRunning)
        {
            if (!holding)
            {
                holding = true;
                holdSince = now;
            }

            if (now - holdSince >= HOLD_MS)
                released = Release::Held;
        }
        else
            holding = false;

        if (released != Release::None)
            return;

        uint32_t const age = now - start;

        // The limit does not cut a hold that is on its way: every mob is on a tank and the 1.5 s are not over.
        if (age >= NEVER_PAST_MS || (age >= LIMIT_MS && !facts.onTanks))
            released = Release::Limit;
    }
};

// What one bot keeps for itself: its own releases and its order on an idle mob.
struct Clock
{
    uint32_t fight = 0;  // the fight this state belongs to, 0 while there is only an order
    bool started = false;
    uint32_t start = 0;  // when the bot began to wait out its order or the fight
    uint32_t seen = 0;   // the last time it had either
    Release released = Release::None;
};

// The fight starts with the first mob in combat with the group (R3) and lasts while a member is in combat, so a mob
// missing from one read of the list does not end it and restart the clock.
inline bool FightOn(Fight const& fight, bool mobInCombat, bool memberInCombat, bool ownTargetInCombat)
{
    return mobInCombat || (fight.On() && memberInCombat) || ownTargetInCombat;
}

// A release lasts as long as its fight. An order that did not become one lapses after the limit.
inline bool Lapsed(Clock const& clock, Fight const& fight, uint32_t now)
{
    return clock.fight ? clock.fight != fight.id : now - clock.seen >= LIMIT_MS;
}

// False when Waits reads none of the bot's own facts: nothing to wait for, or a release that still stands.
inline bool NeedsOwnFacts(Clock const& clock, Fight const& fight, bool orderOnIdle, uint32_t now)
{
    return (fight.On() || orderOnIdle) && (clock.released == Release::None || Lapsed(clock, fight, now));
}

// True while the bot waits. `facts` adds the bot's own reading to the group's.
inline bool Waits(Clock& clock, Fight const& fight, Facts const& facts, uint32_t now)
{
    if (Lapsed(clock, fight, now))
        clock = Clock();

    // Nothing to wait for now. The state stays: the order's mob may not show as in combat yet.
    if (!fight.On() && !facts.orderOnIdle)
        return false;

    if (!clock.started)
    {
        clock.started = true;
        clock.start = now;
    }

    clock.seen = now;
    clock.fight = fight.id;

    if (clock.released != Release::None)
        return false;

    auto release = [&clock](Release reason)
    {
        clock.released = reason;
        return false;
    };

    if (!facts.applies)
        return release(Release::NotTrash);

    if (facts.ownVictim)
        return release(Release::OwnVictim);

    if (!facts.tankNear && !facts.mobOnTank)
        return release(Release::NoTank);

    if (fight.On())
        return fight.released != Release::None ? release(fight.released) : true;

    if (facts.danger)
        return release(Release::Danger);

    uint32_t const age = now - clock.start;
    if (facts.tankSameTarget)
        return age >= LIMIT_MS ? release(Release::Limit) : true;

    return age >= ORDER_MS ? release(Release::NoTankOnOrder) : true;
}

// One state per key, freed when nobody has asked for it for IDLE_MS. Safe to call from several map threads.
inline constexpr int32_t IDLE_MS = 60000;

template <class Key, class State>
class Registry
{
public:
    std::shared_ptr<State> Get(Key const& key, uint32_t now)
    {
        // Signed: another thread may have stored a time a little after `now`.
        auto idle = [now](uint32_t since) { return static_cast<int32_t>(now - since) >= IDLE_MS; };

        std::lock_guard<std::mutex> guard(_lock);
        if (idle(_swept))
        {
            _swept = now;
            for (auto it = _entries.begin(); it != _entries.end();)
                it = idle(it->second.used) ? _entries.erase(it) : std::next(it);
        }

        Entry& entry = _entries[key];
        if (!entry.state)
            entry.state = std::make_shared<State>();

        entry.used = now;
        return entry.state;
    }

    std::size_t Size()
    {
        std::lock_guard<std::mutex> guard(_lock);
        return _entries.size();
    }

private:
    struct Entry
    {
        std::shared_ptr<State> state;
        uint32_t used = 0;
    };

    std::mutex _lock;
    std::map<Key, Entry> _entries;
    uint32_t _swept = 0;
};
}  // namespace WaitForTank

#endif
