#include "DamageInternal.h"

#include <string>

using namespace SDK;

// Damage numbers, hit reactions and crit sounds, the way the game's execution did it: one cue per hit, tagged by
// the kind of target. The client's OrionGameplayCueManager draws the number and picks its style from the cue's
// source tags (GameplayEffect.DamageType.Basic = physical, else energy; Damage.CriticalStrike; Damage.Cleaved).
namespace Damage {
    namespace {
        constexpr uintptr_t WEAK_ASSIGN = 0xEB18A0;  // FWeakObjectPtr = UObject*

        const wchar_t* TargetKind(AActor* target, const FGameplayEffectSpec* spec) {
            if (spec->Period > 0.0f) return L"DoT";
            if (!target || !IsValidUE4Object(target)) return L"Minion";
            if (target->IsA(AOrionCharHero::StaticClass())) return L"Hero";
            if (target->IsA(AOrionDamageableObjective_Core::StaticClass())) return L"Core";
            if (target->IsA(AOrionDamageableObjective_Base::StaticClass()))
                return target->Class->GetName().find("Inhib") != std::string::npos ? L"Inhibitor" : L"Tower";
            return L"Minion";
        }

        void Send(UAbilitySystemComponent* target, const std::wstring& tagName, float amount, FGameplayCueParameters cue) {
            FGameplayTag tag{};
            tag.TagName = Core::Name(tagName);
            cue.NormalizedMagnitude = amount;
            cue.RawMagnitude = amount;
            cue.OriginalTag = tag;
            cue.MatchedTagName = tag;
            target->NetMulticast_InvokeGameplayCueExecuted_WithParams(tag, FPredictionKey{}, cue);
        }
    }

    void SendDamageCues(ExecuteParams* params, const DamageResult& r) {
        UAbilitySystemComponent* target = params->ExecutionParams.TargetAbilitySystemComponent.Get();
        FGameplayEffectSpec* spec = params->ExecutionParams.OwningSpec;
        if (!target || r.total <= 0.0f || r.noNumbers) return;
        UAbilitySystemComponent* source = Core::InstigatorOf(spec->EffectContext);
        AActor* sourceActor = source ? source->AvatarActor : nullptr;

        // The hit's own tags (they carry the damage type). The containers point at these vectors; the multicast
        // copies what it sends.
        HitTags hit;
        BuildHitTags(spec, hit);
        if (r.crit) {
            FGameplayTag critTag{};
            critTag.TagName = Core::Name(L"Damage.CriticalStrike");
            hit.sourceTags.push_back(critTag);
        }

        // The effect context is copied as raw bytes without taking a reference; the multicast takes its own.
        FGameplayCueParameters cue{};
        cue.AbilityLevel = static_cast<int32>(spec->Level);
        cue.EffectContext = spec->EffectContext;
        if (sourceActor) {
            Core::At<void (*)(void*, UObject*)>(WEAK_ASSIGN)(&cue.Instigator, sourceActor);
            Core::At<void (*)(void*, UObject*)>(WEAK_ASSIGN)(&cue.EffectCauser, sourceActor);
        }
        if (target->AvatarActor) {
            const FVector at = target->AvatarActor->K2_GetActorLocation();
            cue.Location.X = at.X; cue.Location.Y = at.Y; cue.Location.Z = at.Z;
        }
        PointAt(cue.AggregatedSourceTags, hit.sourceTags, hit.sourceParents);
        PointAt(cue.AggregatedTargetTags, hit.targetTags, hit.targetParents);

        const std::wstring kind = TargetKind(target->AvatarActor, spec);
        if (r.shieldLoss > 0.0f) Send(target, L"GameplayCue.ShieldDamage." + kind, r.shieldLoss, cue);
        if (r.healthLoss > 0.0f) Send(target, L"GameplayCue.Damage." + kind, r.healthLoss, cue);
        if (r.crit) Send(target, L"GameplayCue.Damage.CriticalHit", r.healthLoss + r.shieldLoss, cue);
    }
}
