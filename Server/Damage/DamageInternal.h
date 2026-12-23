#pragma once

// Shared by the files of the damage module. Code outside Damage/ uses Damage.h.

#include "../Core/Engine.h"
#include "../SDKv45/GameplayAbilities_parameters.hpp"

#include <vector>

namespace Damage {
    using ExecuteParams = SDK::Params::GameplayEffectExecutionCalculation_Execute;

    // The hit's tags, as the engine passes them when it reads captured stats. Modifiers with a tag filter, such
    // as a turret's resistance that skips basic damage, only work when these are given. The containers point
    // into the vectors, so a HitTags must stay where it was built.
    struct HitTags {
        std::vector<SDK::FGameplayTag> sourceTags, sourceParents, targetTags, targetParents;
        SDK::FGameplayTagContainer source{}, target{};
    };

    void PointAt(SDK::FGameplayTagContainer& c, std::vector<SDK::FGameplayTag>& tags, std::vector<SDK::FGameplayTag>& parents);
    void BuildHitTags(const SDK::FGameplayEffectSpec* spec, HitTags& h);

    // What the effect is, from its tags. Cached per effect class.
    struct EffectTraits { bool basic = false, ability = false, canCleave = false, noNumbers = false; };
    EffectTraits TraitsOf(const SDK::FGameplayEffectSpec* spec);

    struct DamageResult {
        float raw = 0, afterCrit = 0, armor = 0, reduction = 0, total = 0;
        float shieldLoss = 0, healthLoss = 0;
        float lifeSteal = 0, perseverance = 0, mana = 0;
        float health = 0;   // the target's health before the hit
        bool basic = false, ability = false, crit = false, minHealthClamped = false, cleaved = false, noNumbers = false;
    };

    // Calculation.cpp
    DamageResult CalculateDamage(ExecuteParams* params);
    DamageResult CalculateExecute(ExecuteParams* params);
    const SDK::FGameplayAttribute* ShieldAttribute();

    // Signals.cpp
    void FireHitSignals(ExecuteParams* params, const DamageResult& r);

    // Cues.cpp
    void SendDamageCues(ExecuteParams* params, const DamageResult& r);
}
