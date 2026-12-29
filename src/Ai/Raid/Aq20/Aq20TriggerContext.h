/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AQ20TRIGGERCONTEXT_H
#define PLAYERBOTS_AQ20TRIGGERCONTEXT_H

#include "Aq20Triggers.h"
#include "NamedObjectContext.h"

class RaidAq20TriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidAq20TriggerContext()
    {
        creators["aq20 move to crystal"] = &RaidAq20TriggerContext::move_to_crystal;
        creators["ossirian pet stance"] = &RaidAq20TriggerContext::ossirian_pet_stance;
        creators["ossirian attack hold"] = &RaidAq20TriggerContext::ossirian_attack_hold;
        creators["kurinnaxx sand trap"] = &RaidAq20TriggerContext::kurinnaxx_sand_trap;
        creators["ayamiss larva"] = &RaidAq20TriggerContext::ayamiss_larva;
        creators["moam arcane eruption"] = &RaidAq20TriggerContext::moam_arcane_eruption;
    }

private:
    static Trigger* move_to_crystal(PlayerbotAI* botAI) { return new Aq20MoveToCrystalTrigger(botAI); }
    static Trigger* ossirian_pet_stance(PlayerbotAI* botAI) { return new OssirianPetStanceTrigger(botAI); }
    static Trigger* ossirian_attack_hold(PlayerbotAI* botAI) { return new OssirianAttackHoldTrigger(botAI); }
    static Trigger* kurinnaxx_sand_trap(PlayerbotAI* botAI) { return new KurinnaxxSandTrapTrigger(botAI); }
    static Trigger* ayamiss_larva(PlayerbotAI* botAI) { return new AyamissLarvaTrigger(botAI); }
    static Trigger* moam_arcane_eruption(PlayerbotAI* botAI) { return new MoamArcaneEruptionTrigger(botAI); }
};

#endif
