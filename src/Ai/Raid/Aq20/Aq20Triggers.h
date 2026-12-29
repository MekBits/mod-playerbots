/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AQ20TRIGGERS_H
#define PLAYERBOTS_AQ20TRIGGERS_H

#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Trigger.h"

class Aq20MoveToCrystalTrigger : public Trigger
{
public:
    Aq20MoveToCrystalTrigger(PlayerbotAI* botAI) : Trigger(botAI, "aq20 move to crystal") {}
    bool IsActive() override;
};

// The walk to a crystal lasts many seconds, so a pet hold half a second late costs nothing.
inline constexpr int32 OSSIRIAN_PET_CHECK_INTERVAL_MS = 500;

class OssirianPetStanceTrigger : public Trigger
{
public:
    OssirianPetStanceTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "ossirian pet stance", OSSIRIAN_PET_CHECK_INTERVAL_MS) {}
    bool IsActive() override;
};

class OssirianAttackHoldTrigger : public Trigger
{
public:
    OssirianAttackHoldTrigger(PlayerbotAI* botAI) : Trigger(botAI, "ossirian attack hold") {}
    bool IsActive() override;
};

class KurinnaxxSandTrapTrigger : public Trigger
{
public:
    KurinnaxxSandTrapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "kurinnaxx sand trap") {}
    bool IsActive() override;
};

// A larva walks for 7-9 s, so a check twice a second is enough.
inline constexpr int32 AYAMISS_LARVA_CHECK_INTERVAL_MS = 500;

class AyamissLarvaTrigger : public Trigger
{
public:
    AyamissLarvaTrigger(PlayerbotAI* botAI)
        : Trigger(botAI, "ayamiss larva", AYAMISS_LARVA_CHECK_INTERVAL_MS) {}
    bool IsActive() override;
};

class MoamArcaneEruptionTrigger : public Trigger
{
public:
    MoamArcaneEruptionTrigger(PlayerbotAI* botAI) : Trigger(botAI, "moam arcane eruption") {}
    bool IsActive() override;
};
#endif
