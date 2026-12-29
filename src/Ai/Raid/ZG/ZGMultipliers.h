/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ZGMULTIPLIERS_H
#define PLAYERBOTS_ZGMULTIPLIERS_H

#include "EncounterHelpers.h"
#include "Multiplier.h"
#include "ZGHelpers.h"
#include <optional>

class ZulGurubEncounterMultiplier : public Multiplier
{
public:
    ZulGurubEncounterMultiplier(PlayerbotAI* botAI, std::string const name) : Multiplier(botAI, name) {}
    ZulGurubEncounterMultiplier(PlayerbotAI* botAI, std::string const name, ZulGurubHelpers::ZulGurubBosses boss)
        : Multiplier(botAI, name), _boss(boss)
    {
    }

    float GetValue(Action* action) final
    {
        bool const inProgress =
            _boss ? EncounterHelpers::IsBossInProgress(bot, ZulGurubHelpers::ZG_MAP_ID, static_cast<uint32>(*_boss))
                  : EncounterHelpers::IsEncounterInProgress(bot, ZulGurubHelpers::ZG_MAP_ID);
        return inProgress ? GetValueInEncounter(action) : 1.0f;
    }

protected:
    virtual float GetValueInEncounter(Action* action) = 0;

private:
    std::optional<ZulGurubHelpers::ZulGurubBosses> const _boss;
};

class HakkarKeepPoisonousBloodMultiplier : public ZulGurubEncounterMultiplier
{
public:
    HakkarKeepPoisonousBloodMultiplier(PlayerbotAI* botAI)
        : ZulGurubEncounterMultiplier(botAI, "hakkar keep poisonous blood")
    {
    }

protected:
    float GetValueInEncounter(Action* action) override;
};

class HighPriestThekalHoldTrioMultiplier : public ZulGurubEncounterMultiplier
{
public:
    HighPriestThekalHoldTrioMultiplier(PlayerbotAI* botAI)
        : ZulGurubEncounterMultiplier(botAI, "high priest thekal hold trio",
                                      ZulGurubHelpers::ZulGurubBosses::DATA_THEKAL)
    {
    }

protected:
    float GetValueInEncounter(Action* action) override;
};

class HighPriestVenoxisKeepRangedOutOfMeleeMultiplier : public ZulGurubEncounterMultiplier
{
public:
    HighPriestVenoxisKeepRangedOutOfMeleeMultiplier(PlayerbotAI* botAI)
        : ZulGurubEncounterMultiplier(botAI, "high priest venoxis keep ranged out of melee",
                                      ZulGurubHelpers::ZulGurubBosses::DATA_VENOXIS)
    {
    }

protected:
    float GetValueInEncounter(Action* action) override;
};

class JindoTheHexxerKeepDelusionsMultiplier : public ZulGurubEncounterMultiplier
{
public:
    JindoTheHexxerKeepDelusionsMultiplier(PlayerbotAI* botAI)
        : ZulGurubEncounterMultiplier(botAI, "jin'do the hexxer keep delusions",
                                      ZulGurubHelpers::ZulGurubBosses::DATA_JINDO)
    {
    }

protected:
    float GetValueInEncounter(Action* action) override;
};

class BloodlordMandokirCauseNoThreatUnderGazeMultiplier : public ZulGurubEncounterMultiplier
{
public:
    BloodlordMandokirCauseNoThreatUnderGazeMultiplier(PlayerbotAI* botAI)
        : ZulGurubEncounterMultiplier(botAI, "bloodlord mandokir cause no threat under gaze",
                                      ZulGurubHelpers::ZulGurubBosses::DATA_MANDOKIR)
    {
    }

protected:
    float GetValueInEncounter(Action* action) override;
};

#endif
