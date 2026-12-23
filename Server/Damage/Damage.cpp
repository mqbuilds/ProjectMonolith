#include "Damage.h"
#include "DamageInternal.h"

#include <cstring>
#include <unordered_map>

using namespace SDK;

namespace Damage {
    namespace {
        void AppendTags(std::vector<FGameplayTag>& tags, std::vector<FGameplayTag>& parents, const FGameplayTagContainer& c) {
            for (int32 i = 0; i < c.GameplayTags.Count(); ++i) tags.push_back(c.GameplayTags[i]);
            for (int32 i = 0; i < c.ParentTags.Count(); ++i) parents.push_back(c.ParentTags[i]);
        }

        // One output modifier for an attribute of the target (Health or Shield), in memory the engine frees itself.
        void FillModifier(FGameplayModifierEvaluatedData* out, const FGameplayAttribute& from, const wchar_t* name, float loss) {
            memset(out, 0, sizeof(FGameplayModifierEvaluatedData));
            const size_t chars = wcslen(name) + 1;
            auto* str = static_cast<wchar_t*>(EngineLogic::Malloc(chars * sizeof(wchar_t), 0));
            memcpy_s(str, chars * sizeof(wchar_t), name, chars * sizeof(wchar_t));
            out->Attribute.Attribute = from.Attribute;
            out->Attribute.AttributeOwner = from.AttributeOwner;
            out->Attribute.AttributeName.Data = str;
            out->Attribute.AttributeName.NumElements = static_cast<int32>(chars);
            out->Attribute.AttributeName.MaxElements = static_cast<int32>(chars);
            out->ModifierOp = EGameplayModOp::Additive;
            out->Magnitude = -loss;
            out->IsValid = true;
        }

        void ApplyDamage(UOrionDamage* damageObject, ExecuteParams* params, const DamageResult& r) {
            const FGameplayAttribute& health = damageObject->RelevantAttributesToCapture[0].AttributeToCapture;
            if (!health.Attribute || reinterpret_cast<uintptr_t>(health.Attribute) == 0xffffffff) return;
            const FGameplayAttribute* shield = ShieldAttribute();
            const bool withShield = r.shieldLoss > 0.0f && shield;

            const int32 count = withShield ? 2 : 1;
            auto* mods = static_cast<FGameplayModifierEvaluatedData*>(EngineLogic::Malloc(sizeof(FGameplayModifierEvaluatedData) * count, 0));
            FillModifier(&mods[0], health, L"Health", r.healthLoss);
            if (withShield) FillModifier(&mods[1], *shield, L"Shield", r.shieldLoss);

            FGameplayEffectCustomExecutionOutput& out = params->OutExecutionOutput;
            out.OutputModifiers.Data = mods;
            out.OutputModifiers.NumElements = count;
            out.OutputModifiers.MaxElements = count;
            out.bHandledGameplayCuesManually = false;
            out.bHandledStackCountManually = false;
            out.bTriggerConditionalGameplayEffects = true;
        }

        // An effect the attacker gives itself after a hit (lifesteal, perseverance shield, mana), with the amount in
        // the SetByCaller tag that the game's own template reads.
        void ApplyToSource(UAbilitySystemComponent* source, TSubclassOf<UGameplayEffect> effect, const wchar_t* tag, float amount) {
            if (!source || !effect.Get() || amount <= 0.0f) return;
            FGameplayTag dataTag{};
            dataTag.TagName = Core::Name(tag);
            Core::OwnedContext context(source->MakeEffectContext());
            Core::OwnedSpec spec(source->MakeOutgoingSpec(effect, 1.0f, context.Get()));
            Core::OwnedSpec withAmount(UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(spec.Get(), dataTag, amount));
            source->BP_ApplyGameplayEffectSpecToSelf(withAmount.Get());
        }

        void ApplySourceEffects(UOrionDamage* damageObject, ExecuteParams* params, const DamageResult& r) {
            if (r.lifeSteal <= 0.0f && r.perseverance <= 0.0f && r.mana <= 0.0f) return;
            UAbilitySystemComponent* source = Core::InstigatorOf(params->ExecutionParams.OwningSpec->EffectContext);
            ApplyToSource(source, damageObject->LifeStealGameplayEffect, L"SetByCaller.Lifesteal", r.lifeSteal);
            ApplyToSource(source, damageObject->PerseveranceShieldGameplayEffect, L"SetByCaller.MaxShield", r.perseverance);
            ApplyToSource(source, damageObject->DamageToEnergyConversionGameplayEffect, L"SetByCaller.Mana", r.mana);
        }
    }

    void PointAt(FGameplayTagContainer& c, std::vector<FGameplayTag>& tags, std::vector<FGameplayTag>& parents) {
        c.GameplayTags.Data = tags.data();
        c.GameplayTags.NumElements = c.GameplayTags.MaxElements = static_cast<int32>(tags.size());
        c.ParentTags.Data = parents.data();
        c.ParentTags.NumElements = c.ParentTags.MaxElements = static_cast<int32>(parents.size());
    }

    void BuildHitTags(const FGameplayEffectSpec* spec, HitTags& h) {
        if (!spec) return;
        AppendTags(h.sourceTags, h.sourceParents, spec->CapturedSourceTags.CapturedActorTags);
        AppendTags(h.sourceTags, h.sourceParents, spec->CapturedSourceTags.CapturedSpecTags);
        AppendTags(h.sourceTags, h.sourceParents, spec->CapturedSourceTags.ScopedTags);
        if (spec->Def) AppendTags(h.sourceTags, h.sourceParents, spec->Def->InheritableGameplayEffectTags.CombinedTags);
        AppendTags(h.sourceTags, h.sourceParents, spec->DynamicAssetTags);
        AppendTags(h.targetTags, h.targetParents, spec->CapturedTargetTags.CapturedActorTags);
        AppendTags(h.targetTags, h.targetParents, spec->CapturedTargetTags.CapturedSpecTags);
        AppendTags(h.targetTags, h.targetParents, spec->CapturedTargetTags.ScopedTags);
        PointAt(h.source, h.sourceTags, h.sourceParents);
        PointAt(h.target, h.targetTags, h.targetParents);
    }

    EffectTraits TraitsOf(const FGameplayEffectSpec* spec) {
        static std::unordered_map<const UGameplayEffect*, EffectTraits> cache;
        if (!spec || !spec->Def) return {};
        auto it = cache.find(spec->Def);
        if (it != cache.end()) return it->second;
        const FGameplayTagContainer& tags = spec->Def->InheritableGameplayEffectTags.CombinedTags;
        EffectTraits t;
        t.basic = Core::HasTag(tags, Core::Name(L"GameplayEffect.DamageType.Basic"));
        t.ability = Core::HasTag(tags, Core::Name(L"GameplayEffect.DamageType.Ability"));
        t.canCleave = Core::HasTag(tags, Core::Name(L"GameplayEffect.DamageTrait.CanCleave"));
        t.noNumbers = Core::HasTag(tags, Core::Name(L"GameplayEffect.DamageTrait.Special.NoDamageNumbers"));
        cache.emplace(spec->Def, t);
        return t;
    }

    void DoDamagePipeline(UOrionDamage* damageObject, ExecuteParams* params) {
        const bool execute = damageObject->IsA(UOrionExecute::StaticClass());
        const DamageResult r = execute ? CalculateExecute(params) : CalculateDamage(params);
        ApplyDamage(damageObject, params, r);
        ApplySourceEffects(damageObject, params, r);
        FireHitSignals(params, r);
        SendDamageCues(params, r);
    }
}
