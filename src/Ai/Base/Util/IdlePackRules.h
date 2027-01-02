/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_IDLEPACKRULES_H
#define PLAYERBOTS_IDLEPACKRULES_H

#include <cmath>
#include <cstddef>
#include <vector>

// Where an idle creature attacks a bot, and how a bot picks a target that is not behind one. The header uses
// only the standard library, so a test builds it alone. The way of sampling a route and the line of sight
// asked last are adapted from mod-playerbots#3161 (Prowlin).
namespace IdlePackRules
{
inline constexpr float EXTRA_YD = 1.0f;     // margin around the range, only for a point nearer than the bot stands
inline constexpr float STEP_YD = 1.0f;      // distance between the samples of a route
inline constexpr float MIN_WALK_YD = 1.5f;  // a route cut shorter than this is not walked
inline constexpr float NEAR_FACTOR = 2.0f;  // a pack is near when its range is within this times the target's distance
inline constexpr std::size_t RING_POINTS = 12;                // corners of the way round a pack
inline constexpr float RING_MARGIN_YD = EXTRA_YD + 1.0f;      // the straight lines between them stay this far out

struct Point
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

// What the core tests in Creature::CanStartAttack: the centre-to-centre distance in 3D, and, unless the creature
// flies, the height difference less both object sizes.
struct Reach
{
    Point center;
    float range = 0.0f;   // aggro range plus the creature's combat distance
    float height = 0.0f;  // the height difference the creature accepts
    float sizes = 0.0f;   // object size of the creature plus that of the bot
    bool flies = false;
};

inline float DistSq(Point const& a, Point const& b)
{
    float const dx = a.x - b.x;
    float const dy = a.y - b.y;
    float const dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}

inline float Dist(Point const& a, Point const& b) { return std::sqrt(DistSq(a, b)); }

inline Point Lerp(Point const& a, Point const& b, float t)
{
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

// Range, then height, then sight: sight is the costly test and is asked last.
template <class Sight>
bool Within(Reach const& pack, Point const& at, float margin, Sight const& sight)
{
    if (pack.range <= 0.0f)
        return false;

    float const range = pack.range + margin;
    if (DistSq(at, pack.center) >= range * range)
        return false;

    if (!pack.flies && std::fmax(0.0f, std::fabs(at.z - pack.center.z) - pack.sizes) > pack.height)
        return false;

    return sight(at);
}

// The creature would attack a bot at this point.
template <class Sight>
bool Inside(Reach const& pack, Point const& at, Sight const& sight)
{
    return Within(pack, at, 0.0f, sight);
}

// A bot must not go to this point: the creature would attack there, or the point is within one yard more than
// the range and nearer the creature than the bot stands now. A bot that stands in that yard can always leave.
template <class Sight>
bool Unsafe(Reach const& pack, Point const& at, Point const& bot, Sight const& sight)
{
    bool const nearer = DistSq(at, pack.center) < DistSq(bot, pack.center);
    return Within(pack, at, nearer ? EXTRA_YD : 0.0f, sight);
}

// A pack could cut a route to a target at this distance: its range comes within NEAR_FACTOR times that distance.
inline bool Near(Reach const& pack, Point const& bot, float targetDist)
{
    return Dist(bot, pack.center) - pack.range <= NEAR_FACTOR * targetDist;
}

struct Cut
{
    bool cut = false;    // a sample of the route is unsafe
    float safe = 0.0f;   // length of the route that may be walked
    float total = 0.0f;  // length of the whole route
    std::size_t pack = 0;  // the index of the pack that cut it
};

// A route is worth walking when nothing is cut or at least MIN_WALK_YD is left.
inline bool Walkable(Cut const& cut) { return !cut.cut || cut.safe >= MIN_WALK_YD; }

// Samples the route about every yard from its start, which is where the bot stands and is not tested.
// `sight(pack, point)` gets the index of the pack in `packs`.
template <class Sight>
Cut SafeLength(std::vector<Point> const& route, std::vector<Reach> const& packs, Sight const& sight)
{
    Cut result;
    if (route.size() < 2)
        return result;

    for (std::size_t i = 1; i < route.size(); ++i)
        result.total += Dist(route[i - 1], route[i]);

    result.safe = result.total;

    Point const& bot = route.front();
    float walked = 0.0f;
    float lastSafe = 0.0f;
    for (std::size_t i = 1; i < route.size(); ++i)
    {
        float const length = Dist(route[i - 1], route[i]);
        unsigned const steps = static_cast<unsigned>(std::ceil(length / STEP_YD));
        for (unsigned step = 1; step <= steps; ++step)
        {
            float const t = static_cast<float>(step) / static_cast<float>(steps);
            Point const at = Lerp(route[i - 1], route[i], t);
            for (std::size_t pack = 0; pack < packs.size(); ++pack)
            {
                if (Unsafe(packs[pack], at, bot, [&](Point const& point) { return sight(pack, point); }))
                {
                    result.cut = true;
                    result.safe = lastSafe;
                    result.pack = pack;
                    return result;
                }
            }

            lastSafe = walked + length * t;
        }

        walked += length;
    }

    return result;
}

struct Circle
{
    Point center;
    float radius = 0.0f;
};

// One circle round a pack and every pack whose range overlaps it, directly or through another.
inline Circle Around(std::vector<Reach> const& packs, std::size_t first)
{
    std::vector<std::size_t> linked{first};
    std::vector<bool> taken(packs.size(), false);
    taken[first] = true;
    for (std::size_t next = 0; next < linked.size(); ++next)
    {
        Reach const& from = packs[linked[next]];
        for (std::size_t pack = 0; pack < packs.size(); ++pack)
        {
            float const reach = from.range + packs[pack].range;
            if (!taken[pack] && DistSq(from.center, packs[pack].center) < reach * reach)
            {
                taken[pack] = true;
                linked.push_back(pack);
            }
        }
    }

    Circle circle;
    float const share = 1.0f / static_cast<float>(linked.size());
    for (std::size_t pack : linked)
    {
        circle.center.x += packs[pack].center.x * share;
        circle.center.y += packs[pack].center.y * share;
        circle.center.z += packs[pack].center.z * share;
    }

    for (std::size_t pack : linked)
        circle.radius = std::fmax(circle.radius, Dist(circle.center, packs[pack].center) + packs[pack].range);

    return circle;
}

// The corners of the way round a circle, the first one nearest `from`. They stand so far out that the straight lines
// between them keep the margin.
inline std::vector<Point> Ring(Point const& centre, float radius, Point const& from, bool clockwise)
{
    float const step = 2.0f * 3.14159265f / static_cast<float>(RING_POINTS);
    float const out = (radius + RING_MARGIN_YD) / std::cos(step / 2.0f);
    float const start = std::atan2(from.y - centre.y, from.x - centre.x);
    std::vector<Point> ring;
    for (std::size_t i = 0; i < RING_POINTS; ++i)
    {
        float const angle = start + (clockwise ? -step : step) * static_cast<float>(i);
        ring.push_back({centre.x + out * std::cos(angle), centre.y + out * std::sin(angle), centre.z});
    }

    return ring;
}

// The route a bot still has on a leg it walks: its position, then the points of the leg beyond the stretch nearest
// to it. A route has no other start than the bot, as SafeLength wants.
inline std::vector<Point> LeftOfLeg(std::vector<Point> const& leg, Point const& bot)
{
    std::vector<Point> left{bot};
    if (leg.size() < 2)
    {
        left.insert(left.end(), leg.begin(), leg.end());
        return left;
    }

    std::size_t stretch = 0;
    float nearest = -1.0f;
    for (std::size_t i = 0; i + 1 < leg.size(); ++i)
    {
        Point const& a = leg[i];
        Point const& b = leg[i + 1];
        float const length = DistSq(a, b);
        float const t = length > 0.0f ? std::fmin(1.0f, std::fmax(0.0f, ((bot.x - a.x) * (b.x - a.x) +
                                                                          (bot.y - a.y) * (b.y - a.y) +
                                                                          (bot.z - a.z) * (b.z - a.z)) / length))
                                      : 0.0f;
        float const away = DistSq(bot, Lerp(a, b, t));
        if (nearest < 0.0f || away < nearest)
        {
            nearest = away;
            stretch = i;
        }
    }

    left.insert(left.end(), leg.begin() + static_cast<std::ptrdiff_t>(stretch) + 1, leg.end());
    return left;
}

// A leg that a bot still walks is safe when no pack cuts what is left of it.
template <class Sight>
bool LegStillSafe(std::vector<Point> const& leg, Point const& bot, std::vector<Reach> const& packs, Sight const& sight)
{
    return !SafeLength(LeftOfLeg(leg, bot), packs, sight).cut;
}

// Choose first, check after. `choose(excluded)` returns the bot's pick without the excluded ones, or null. A
// pick that is not blocked is the answer. Else the next picks are made until one is neither blocked nor
// controlled. The first pick is not tested for control. When nothing is left, the first pick stands. Nothing
// caps the number of picks: a cap could leave a bot idle while a later mob is free.
template <class Set, class Choose, class Key, class Blocked, class Controlled>
auto FirstFree(Set excluded, Choose const& choose, Key const& key, Blocked const& blocked, Controlled const& controlled)
{
    auto const first = choose(excluded);
    if (!first || !blocked(first))
        return first;

    excluded.insert(key(first));
    while (auto const next = choose(excluded))
    {
        if (!excluded.insert(key(next)).second)
            break;

        if (!blocked(next) && !controlled(next))
            return next;
    }

    return first;
}
}  // namespace IdlePackRules

#endif
