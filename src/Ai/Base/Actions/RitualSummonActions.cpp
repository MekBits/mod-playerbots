/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RitualSummonActions.h"

#include "SpellHistory.h"
#include <list>
#include <map>
#include <mutex>

#include "CellImpl.h"
#include "Event.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "NearestGameObjects.h"
#include "PlayerbotAIConfig.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"
#include "RitualStateValue.h"

static constexpr uint32 SPELL_RITUAL_OF_SUMMONING = 698;
static constexpr uint32 SPELL_MEETING_STONE_SUMMON = 23598;
static constexpr uint32 ITEM_SOUL_SHARD = 6265;
static constexpr float RITUAL_PORTAL_RANGE = 30.0f;
static constexpr time_t STONE_WALK_SECONDS = 60;
// Covers a cast time before the channel starts (the summoning stone's portal spell casts for 5 seconds).
static constexpr time_t CHANNEL_START_SECONDS = 8;
static constexpr time_t CLAIM_SECONDS = 10;

namespace
{
    // One summoner per target, so a "ritual" sent to party chat starts one ritual and not one per bot.
    // Bots on different maps update in parallel.
    std::mutex claimsLock;
    std::map<ObjectGuid, std::pair<ObjectGuid, time_t>> claims;

    bool IsClaimedByOther(ObjectGuid target, ObjectGuid summoner)
    {
        std::lock_guard<std::mutex> guard(claimsLock);
        auto const claim = claims.find(target);
        return claim != claims.end() && claim->second.first != summoner && claim->second.second > time(nullptr);
    }

    bool Claim(ObjectGuid target, ObjectGuid summoner, time_t seconds)
    {
        std::lock_guard<std::mutex> guard(claimsLock);
        auto const claim = claims.find(target);
        time_t const now = time(nullptr);
        if (claim != claims.end() && claim->second.first != summoner && claim->second.second > now)
            return false;

        claims[target] = {summoner, now + seconds};
        return true;
    }

    void Release(ObjectGuid target, ObjectGuid summoner)
    {
        std::lock_guard<std::mutex> guard(claimsLock);
        auto const claim = claims.find(target);
        if (claim != claims.end() && claim->second.first == summoner)
            claims.erase(claim);
    }

    std::list<GameObject*> NearbyGameObjects(Player* bot, float range)
    {
        std::list<GameObject*> gos;
        AnyGameObjectInObjectRangeCheck check(bot, range);
        Acore::GameObjectListSearcher<AnyGameObjectInObjectRangeCheck> searcher(bot, gos, check);
        Cell::VisitObjects(bot, searcher, range);
        return gos;
    }

    // Meeting stones include the summoning stone a finished Ritual of Summoning leaves for 5 minutes.
    GameObject* FindMeetingStone(Player* bot, ObjectGuid owner = ObjectGuid::Empty)
    {
        GameObject* nearest = nullptr;
        for (GameObject* go : NearbyGameObjects(bot, sPlayerbotAIConfig.SightDistance))
        {
            if (!go->isSpawned() || go->GetGoType() != GAMEOBJECT_TYPE_MEETINGSTONE)
                continue;

            if (owner && go->GetOwnerGUID() != owner)
                continue;

            if (!nearest || bot->GetDistance(go) < bot->GetDistance(nearest))
                nearest = go;
        }

        return nearest;
    }

    void Dismount(Player* bot)
    {
        if (bot->IsMounted())
            bot->RemoveAurasByType(SPELL_AURA_MOUNTED);
    }

    // Plain text: a bot text needs a row in ai_playerbot_texts, which the module's data/ would have to carry.
    std::string Say(std::string text, std::map<std::string, std::string> const& placeholders = {})
    {
        for (auto const& [from, to] : placeholders)
            PlayerbotTextMgr::replaceAll(text, from, to);

        return text;
    }
}

void AbandonRitual(PlayerbotAI* botAI)
{
    RitualState& state = botAI->GetAiObjectContext()->GetValue<RitualState&>("ritual state")->Get();
    // "follow" does not interrupt a channel, and the bot would stay at the portal.
    if (state.channelSpell)
        botAI->GetBot()->CastStop();
    Release(state.target, botAI->GetBot()->GetGUID());
    state.Clear();
}

GameObject* FindRitualPortalToJoin(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    // Only a player with a client can be summoned, so a group of bots never has a portal to join.
    bool hasClient = false;
    for (GroupReference* ref = group->GetFirstMember(); ref && !hasClient; ref = ref->next())
    {
        Player* member = ref->GetSource();
        hasClient = member && (IsRealPlayer(member) || IsSelfBot(member));
    }

    if (!hasClient)
        return nullptr;

    for (GameObject* go : NearbyGameObjects(bot, RITUAL_PORTAL_RANGE))
    {
        if (!go->isSpawned() || go->GetGoType() != GAMEOBJECT_TYPE_SUMMONING_RITUAL)
            continue;

        GameObjectTemplate const* info = go->GetGOInfo();
        if (go->GetUniqueUseCount() >= info->summoningRitual.reqParticipants)
            continue;

        // Only portals a group member is channeling; GameObject::Use() turns the rest away.
        Unit* owner = go->GetOwner();
        Player* ownerPlayer = owner ? owner->ToPlayer() : nullptr;
        if (!ownerPlayer || ownerPlayer == bot || !bot->IsInSameRaidWith(ownerPlayer) ||
            !ownerPlayer->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
            continue;

        return go;
    }

    return nullptr;
}

bool RitualSummonAction::Execute(Event event)
{
    auto fail = [this](char const* text, std::map<std::string, std::string> placeholders = {})
    {
        botAI->TellError(Say(text, placeholders));
        return false;
    };

    Player* requester = event.getOwner() ? event.getOwner() : GetMaster();
    if (!requester)
        return false;

    GameObject* stone = FindMeetingStone(bot);
    bool const warlock = bot->HasSpell(SPELL_RITUAL_OF_SUMMONING);
    // Bots that cannot lead a ritual stay quiet, so "ritual" in party chat is answered by those who can.
    // A dead or flying bot is one of them: it would only hold the claim.
    if ((!stone && !warlock) || !bot->IsAlive() || bot->IsInFlight())
        return false;

    Player* target = requester;
    std::string name = event.getParam();
    if (!name.empty())
    {
        target = normalizePlayerName(name) ? ObjectAccessor::FindPlayerByName(name) : nullptr;
        if (!target)
            return fail("I can't find %name", {{"%name", event.getParam()}});
    }

    if (target == bot || IsClaimedByOther(target->GetGUID(), bot->GetGUID()))
        return false;

    std::map<std::string, std::string> const named = {{"%name", target->GetName()}};
    if (!bot->IsInSameRaidWith(target))
        return fail("%name is not in my group", named);

    // A bot has no client to accept the summon.
    if (!IsRealPlayer(target) && !IsSelfBot(target))
        return fail("%name is a bot and cannot accept a summon, use summon instead", named);

    if (target->GetMapId() == bot->GetMapId() && bot->IsWithinDistInMap(target, RITUAL_PORTAL_RANGE))
        return fail("%name is already here", named);

    if (bot->IsInCombat())
        return fail("I am in combat");

    RitualState& state = AI_VALUE(RitualState&, "ritual state");
    if (state.stone || state.channelSpell)
        return fail("I am already in a ritual");

    time_t const now = time(nullptr);
    if (stone)
    {
        uint32 const minLevel = stone->GetGOInfo()->meetingstone.minLevel;
        if (bot->GetLevel() >= minLevel && target->GetLevel() >= minLevel)
        {
            Claim(target->GetGUID(), bot->GetGUID(), STONE_WALK_SECONDS);
            state.Clear();
            state.target = target->GetGUID();
            state.stone = stone->GetGUID();
            state.until = now + STONE_WALK_SECONDS;
            botAI->TellMasterNoFacing(
                Say("Summoning %name at the meeting stone, one more of us has to click the portal", named));
            return true;
        }

        if (!warlock)
            return fail("The meeting stone needs level %level",
                        {{"%level", std::to_string(minLevel)}});
    }

    if (!bot->HasItemCount(ITEM_SOUL_SHARD, 1))
        return fail("I need a Soul Shard");

    if (bot->GetSpellHistory()->HasCooldown(SPELL_RITUAL_OF_SUMMONING))
        return fail("Ritual of Summoning is on cooldown");

    Dismount(bot);
    // A follow generator moves the bot again after StopMoving(), and a move cancels the cast.
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
        bot->GetMotionMaster()->Clear();
    bot->StopMoving();
    // CastSpell() only stands a sitting bot up and returns false.
    if (!bot->IsStandState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);

    if (!botAI->CastSpell(SPELL_RITUAL_OF_SUMMONING, bot))
        return fail("I can't cast Ritual of Summoning here");

    Claim(target->GetGUID(), bot->GetGUID(), CLAIM_SECONDS);
    state.Clear();
    state.target = target->GetGUID();
    state.channelSpell = SPELL_RITUAL_OF_SUMMONING;
    state.since = now;
    botAI->TellMasterNoFacing(Say("Summoning %name, two more of us have to click the portal", named));
    return true;
}

bool UseRitualStoneAction::Execute(Event /*event*/)
{
    RitualState& state = AI_VALUE(RitualState&, "ritual state");
    Player* target = ObjectAccessor::FindPlayer(state.target);
    GameObject* stone = botAI->GetGameObject(state.stone);
    if (!target || !stone || !bot->IsInSameRaidWith(target) || time(nullptr) > state.until)
    {
        Release(state.target, bot->GetGUID());
        state.Clear();
        botAI->TellError(Say("I could not use the meeting stone"));
        return false;
    }

    if (!bot->IsWithinDistInMap(stone, stone->GetInteractionDistance()))
        return MoveTo(stone, INTERACTION_DISTANCE / 2);

    if (bot->isMoving())
        bot->StopMoving();

    Dismount(bot);
    // GameObject::Use() summons the player the user has selected.
    bot->SetSelection(target->GetGUID());
    WorldPacket use(CMSG_GAMEOBJ_USE, 8);
    use << stone->GetGUID();
    bot->GetSession()->HandleGameObjectUseOpcode(use);

    state.stone.Clear();
    state.channelSpell = SPELL_MEETING_STONE_SUMMON;
    state.since = time(nullptr);
    return true;
}

bool UseRitualPortalAction::Execute(Event /*event*/)
{
    GameObject* portal = FindRitualPortalToJoin(bot);
    if (!portal)
        return false;

    if (!bot->IsWithinDistInMap(portal, portal->GetInteractionDistance()))
        return MoveTo(portal, INTERACTION_DISTANCE / 2);

    if (bot->isMoving())
        bot->StopMoving();

    Dismount(bot);
    WorldPacket use(CMSG_GAMEOBJ_USE, 8);
    use << portal->GetGUID();
    bot->GetSession()->HandleGameObjectUseOpcode(use);

    // GameObject::Use() keeps the bot in the ritual while it channels this spell.
    GameObjectTemplate const* info = portal->GetGOInfo();
    RitualState& state = AI_VALUE(RitualState&, "ritual state");
    state.Clear();
    state.channelSpell = info->summoningRitual.animSpell ? info->summoningRitual.animSpell : portal->GetSpellId();
    state.since = time(nullptr);
    return true;
}

bool HoldRitualChannelAction::Execute(Event /*event*/)
{
    RitualState& state = AI_VALUE(RitualState&, "ritual state");
    Spell* channel = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    // A stone or portal can start another channel than the spell first cast, so the first one seen counts.
    if (channel && time(nullptr) - state.since <= CHANNEL_START_SECONDS)
        state.channelSpell = channel->GetSpellInfo()->Id;

    bool const channeling = channel && channel->GetSpellInfo()->Id == state.channelSpell;
    if (!channeling && time(nullptr) - state.since > CHANNEL_START_SECONDS)
    {
        // A filled Ritual of Summoning portal leaves the caster a summoning stone; the summon itself is made there.
        GameObject* stone = state.channelSpell == SPELL_RITUAL_OF_SUMMONING && state.target
                                ? FindMeetingStone(bot, bot->GetGUID())
                                : nullptr;
        if (stone)
        {
            Claim(state.target, bot->GetGUID(), STONE_WALK_SECONDS);
            state.channelSpell = 0;
            state.stone = stone->GetGUID();
            state.until = time(nullptr) + STONE_WALK_SECONDS;
            return true;
        }

        Release(state.target, bot->GetGUID());
        state.Clear();
        return false;
    }

    if (state.target)
    {
        bot->SetSelection(state.target);
        Claim(state.target, bot->GetGUID(), CLAIM_SECONDS);
    }

    return true;
}
