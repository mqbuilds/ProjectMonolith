#include "DamageInternal.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <unordered_map>

#include <Windows.h>

using namespace SDK;

namespace Damage {
    namespace {
        constexpr uintptr_t GET_DAMAGE_STATICS = 0x56BF00;
        constexpr uintptr_t CALCULATE_CAPTURED_ATTRIBUTE_MAGNITUDE = 0x3134DE0;

        struct FAggregatorEvaluateParameters {
            const FGameplayTagContainer* SourceTags = nullptr;
            const FGameplayTagContainer* TargetTags = nullptr;
            TArray<FActiveGameplayEffectHandle> IgnoreHandles{};
            FGameplayTagContainer AppliedSourceTagFilter{};
            FGameplayTagContainer AppliedTargetTagFilter{};
            bool IncludePredictiveMods = false;
        };

        // Offsets of the capture definitions in the game's damage statics: 8 + 0x30 * index, in the order the
        // game declares them (read from the statics constructor at GET_DAMAGE_STATICS).
        namespace Cap {
            constexpr __int64 Health = 0x8, BasePower = 0x38, AttackRating = 0x68, AttackRatingCoeffecient = 0x98,
                DamageBonusSource = 0xC8, DamageBonusTarget = 0xF8, DamageResistance = 0x128, ShieldPenetration = 0x158,
                Shield = 0x188, TargetMaxDamage = 0x1B8, LifeStealRating = 0x1E8, LifeGrantRating = 0x218,
                PerseveranceRating = 0x248, DamageToEnergyConversionRating = 0x278, AoERating = 0x2A8, CleaveRating = 0x2D8,
                CriticalDamageChance = 0x308, CriticalDamageBonus = 0x338, BasicResistanceRating = 0x368,
                AbilityResistanceRating = 0x398, BasicPenetrationRating = 0x3C8, AbilityPenetrationRating = 0x3F8,
                BasicPenetrationPCT = 0x428, AbilityPenetrationPCT = 0x458, FlatDamageBonus = 0x488, FlatDamageBlock = 0x4B8,
                MinHealth = 0x4E8;
        }

        __int64 DamageStatics() { return Core::At<__int64 (*)()>(GET_DAMAGE_STATICS)(); }

        // Reads one captured stat of the hit, with the hit's tags so that tag-filtered modifiers apply.
        class Stats {
        public:
            explicit Stats(ExecuteParams* params) : params(params) {
                BuildHitTags(params->ExecutionParams.OwningSpec, tags);
                evaluate.SourceTags = &tags.source;
                evaluate.TargetTags = &tags.target;
            }
            Stats(const Stats&) = delete;
            Stats& operator=(const Stats&) = delete;
            float operator()(__int64 capture) {
                float out = 0.0f;
                Core::At<bool (*)(FGameplayEffectCustomExecutionParameters*, FGameplayEffectAttributeCaptureDefinition*, FAggregatorEvaluateParameters*, float*)>(
                    CALCULATE_CAPTURED_ATTRIBUTE_MAGNITUDE)(&params->ExecutionParams,
                    reinterpret_cast<FGameplayEffectAttributeCaptureDefinition*>(DamageStatics() + capture), &evaluate, &out);
                return out;
            }
        private:
            ExecuteParams* params;
            HitTags tags;
            FAggregatorEvaluateParameters evaluate;
        };

        // The first (uncleaved) hit of each source, for the cleaved hits that follow it in the same attack.
        struct FirstHit { bool valid = false; float unmitigated = 0.0f; bool crit = false; };
        struct StoredHit { float unmitigated; bool crit; ULONGLONG at; };
        std::unordered_map<const void*, StoredHit> firstHits;

        void RememberFirstHit(const void* source, float unmitigated, bool crit) {
            if (!source) return;
            if (firstHits.size() > 512) firstHits.clear();
            firstHits[source] = { unmitigated, crit, GetTickCount64() };
        }

        FirstHit FirstHitOf(const void* source) {
            auto it = firstHits.find(source);
            if (it == firstHits.end() || GetTickCount64() - it->second.at > 1000) return {};
            return { true, it->second.unmitigated, it->second.crit };
        }

        // The game adds Damage.Cleaved to the source's captured spec tags (FTagContainerAggregator::GetSpecTags).
        bool IsCleaved(const FGameplayEffectSpec* spec) {
            const FName cleaved = Core::Name(L"Damage.Cleaved");
            return Core::HasTag(spec->CapturedSourceTags.CapturedSpecTags, cleaved) || Core::HasTag(spec->DynamicAssetTags, cleaved);
        }

        // The game's armor table (Balance/DamageResistanceRating): reduction = R / (R + 100) from 0 up; below 0 the
        // target takes 1 - 0.99^|R| more instead.
        float ArmorReduction(float rating) {
            if (rating >= 0.0f) return rating / (rating + 100.0f);
            return -(1.0f - std::pow(0.99f, -rating));
        }

        bool Roll(float chance) {
            static std::mt19937 rng{ std::random_device{}() };
            return chance > 0.0f && std::uniform_real_distribution<float>(0.0f, 1.0f)(rng) < chance;
        }

        DamageResult Typed(const FGameplayEffectSpec* spec) {
            const EffectTraits traits = TraitsOf(spec);
            DamageResult r;
            r.basic = traits.basic;
            r.ability = traits.ability || !traits.basic;
            r.noNumbers = traits.noNumbers;
            return r;
        }
    }

    const FGameplayAttribute* ShieldAttribute() {
        const FGameplayAttribute& shield = reinterpret_cast<FGameplayEffectAttributeCaptureDefinition*>(DamageStatics() + Cap::Shield)->AttributeToCapture;
        return shield.Attribute ? &shield : nullptr;
    }

    DamageResult CalculateDamage(ExecuteParams* params) {
        FGameplayEffectSpec* spec = params->ExecutionParams.OwningSpec;
        Stats in(params);
        DamageResult r = Typed(spec);
        const EffectTraits traits = TraitsOf(spec);

        // Base damage plus the source's Power times this ability's scaling. Minions and creeps have scaling 0.
        r.raw = in(Cap::BasePower) + in(Cap::AttackRating) * in(Cap::AttackRatingCoeffecient);
        r.afterCrit = r.raw;

        // Cleave: the game applies the hit again to targets near the first one, with Damage.Cleaved added. Those
        // take the source's CleaveRating times the first hit's damage before armor (its crit included) and roll no
        // crit of their own (FScopedCleaveDamageHelper in the game).
        UAbilitySystemComponent* source = Core::InstigatorOf(spec->EffectContext);
        r.cleaved = IsCleaved(spec);
        if (r.cleaved) {
            const FirstHit first = FirstHitOf(source);
            r.crit = first.crit;
            r.afterCrit = (first.valid ? first.unmitigated : r.raw) * (std::max)(0.0f, in(Cap::CleaveRating));
        }
        // Crits: basic damage only. The multiplier is CriticalDamageBonus, which is 1 on every hero; cards add
        // their bonus to it (Shatter Golem 1.0 for 100% bonus damage, Critical Hits 0.75 for 75%).
        else if (r.basic && Roll((std::clamp)(in(Cap::CriticalDamageChance), 0.0f, 1.0f))) {
            r.crit = true;
            r.afterCrit = r.raw * (std::max)(1.0f, in(Cap::CriticalDamageBonus));
        }
        if (!r.cleaved && traits.canCleave) RememberFirstHit(source, r.afterCrit, r.crit);

        // Armor of the matching type after penetration: (armor - flat pen) x (1 - % pen). Percent stats are
        // fractions (0.3 = 30%) and stack, so the sum is clamped, not rescaled.
        const float armor = in(r.basic ? Cap::BasicResistanceRating : Cap::AbilityResistanceRating);
        const float flatPen = in(r.basic ? Cap::BasicPenetrationRating : Cap::AbilityPenetrationRating);
        const float pctPen = (std::clamp)(in(r.basic ? Cap::BasicPenetrationPCT : Cap::AbilityPenetrationPCT), 0.0f, 1.0f);
        r.armor = (armor - flatPen) * (1.0f - pctPen);
        r.reduction = ArmorReduction(r.armor);
        float damage = r.afterCrit * (1.0f - r.reduction);

        // Damage multipliers start at 1 (an effect adds 0.2 for +20%). Flat bonus and block come next, then the
        // resistance, a fraction where 1 = immune, so nothing gets past immunity.
        const float bonusSource = in(Cap::DamageBonusSource);
        const float bonusTarget = in(Cap::DamageBonusTarget);
        damage *= (bonusSource > 0.0f ? bonusSource : 1.0f) * (bonusTarget > 0.0f ? bonusTarget : 1.0f);
        damage = (std::max)(0.0f, damage + in(Cap::FlatDamageBonus) - in(Cap::FlatDamageBlock));
        damage *= 1.0f - (std::min)(in(Cap::DamageResistance), 1.0f);
        const float maxDamage = in(Cap::TargetMaxDamage);
        if (maxDamage > 0.0f) damage = (std::min)(damage, maxDamage);
        r.total = damage;

        // Shield takes the hit first, except the share that shield penetration lets through.
        const float shield = (std::max)(0.0f, in(Cap::Shield));
        const float shieldPen = (std::clamp)(in(Cap::ShieldPenetration), 0.0f, 1.0f);
        r.shieldLoss = (std::min)(shield, damage * (1.0f - shieldPen));
        r.healthLoss = damage - r.shieldLoss;

        // Never below the target's minimum health (used by effects that keep someone alive).
        const float health = in(Cap::Health), minHealth = in(Cap::MinHealth);
        r.health = health;
        if (minHealth > 0.0f && health - r.healthLoss < minHealth) {
            r.healthLoss = (std::max)(0.0f, health - minHealth);
            r.minHealthClamped = true;
        }

        // What the attacker gets back, as a percent of the damage after armor (not capped by the target's
        // health). The target's LifeGrantRating heals whoever hits it. Tag filters on the ratings decide
        // basic-only or ability-only versions.
        r.lifeSteal = (in(Cap::LifeStealRating) + in(Cap::LifeGrantRating)) / 100.0f * r.total;
        // Perseverance (e.g. Shielding Strikes, 20%): a 3 s shield; since 42.1 not from cleaved targets.
        r.perseverance = r.cleaved ? 0.0f : in(Cap::PerseveranceRating) / 100.0f * r.total;
        r.mana = in(Cap::DamageToEnergyConversionRating) / 100.0f * r.total;
        return r;
    }

    // UOrionExecute (StandardExecute, e.g. Cull the Weak on minions): the ability already checked the threshold,
    // so the target loses all of its health down to its minimum health. Shields, armor and scaling do not matter;
    // an immune target is not executed.
    DamageResult CalculateExecute(ExecuteParams* params) {
        Stats in(params);
        DamageResult r = Typed(params->ExecutionParams.OwningSpec);
        if (in(Cap::DamageResistance) >= 1.0f) return r;
        const float health = in(Cap::Health), minHealth = (std::max)(0.0f, in(Cap::MinHealth));
        r.health = health;
        r.healthLoss = (std::max)(0.0f, health - minHealth);
        r.minHealthClamped = minHealth > 0.0f;
        r.raw = r.afterCrit = r.total = r.healthLoss;
        return r;
    }
}
