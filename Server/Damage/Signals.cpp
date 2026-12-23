#include "DamageInternal.h"

#include <algorithm>

using namespace SDK;

// Hit signals for cards and abilities that wait for damage (UOrionAbilityTask_WaitDamage, event keywords).
// The game's damage execution pushed three contexts that the listeners read, then broadcast the keyword
// through the game state's AOrionGameEventManager, keyed by player state and tag. The push of the damage
// context lived only in the stripped execution, so that stack is filled here by hand.
namespace Damage {
    namespace {
        template <typename T> struct Stack { T* data; int32 num; int32 max; };

        // FQualifierContextGameplayEffect: the spec and the ASC it is applied to.
        struct SpecContext { FGameplayEffectSpec* spec; UAbilitySystemComponent* target; };
        // The other party of the event: its ASC, avatar, owning player state, controller and team (4 = none).
        struct AuxContext { UAbilitySystemComponent* asc; AActor* avatar; AActor* playerState; AActor* controller; int32 team; int32 pad; };
        static_assert(sizeof(SpecContext) == 0x10 && sizeof(AuxContext) == 0x28 && sizeof(FQualifierContextDamage) == 0x28, "context layout");

        constexpr uintptr_t DAMAGE_STACK = 0x54BF920;                // TArray<FQualifierContextDamage>
        constexpr uintptr_t PUSH_SPEC = 0x36FAD0, POP_SPEC = 0x36F5A0, PUSH_AUX = 0x36F9A0, POP_AUX = 0x36F4A0;
        constexpr uintptr_t BROADCAST = 0x69B410;            // AOrionGameEventManager: (manager, player state, tag)
        constexpr uintptr_t TEAM_INTERFACE = 0xB60A50, IMPLEMENTS_INTERFACE = 0xD5B310, GET_TEAM = 0x86BA70;
        constexpr int32 MAX_DEPTH = 16;

        AActor* PlayerStateOf(UAbilitySystemComponent* asc) {
            AActor* owner = asc ? asc->OwnerActor : nullptr;
            return owner && IsValidUE4Object(owner) && owner->IsA(AOrionPlayerState_Game::StaticClass()) ? owner : nullptr;
        }

        AuxContext AuxOf(UAbilitySystemComponent* asc) {
            AuxContext aux{ asc, asc->AvatarActor, PlayerStateOf(asc), nullptr, 4, 0 };
            if (aux.playerState) aux.controller = aux.playerState->Owner;
            AActor* teamActor = aux.avatar ? aux.avatar : aux.playerState;
            if (teamActor && Core::At<bool (*)(UClass*, UClass*)>(IMPLEMENTS_INTERFACE)(teamActor->Class, Core::At<UClass* (*)()>(TEAM_INTERFACE)()))
                aux.team = Core::At<int32 (*)(AActor*)>(GET_TEAM)(teamActor);
            return aux;
        }

        float MaxHealthOf(UAbilitySystemComponent* asc) {
            for (int32 i = 0; i < asc->SpawnedAttributes.Count(); i++) {
                UAttributeSet* set = asc->SpawnedAttributes[i];
                if (set && IsValidUE4Object(set) && set->IsA(UOrionHealthSet::StaticClass()))
                    return static_cast<UOrionHealthSet*>(set)->MaxHealth;
            }
            return 0.0f;
        }

        bool PushDamage(const FQualifierContextDamage& context) {
            auto* stack = Core::At<Stack<FQualifierContextDamage>*>(DAMAGE_STACK);
            if (stack->num >= MAX_DEPTH) return false;
            if (stack->max < MAX_DEPTH) {
                // Nothing else in the game grows or shrinks this stack, so a fixed buffer is enough. The old one
                // (if any) stays allocated, once per process.
                auto* data = static_cast<FQualifierContextDamage*>(EngineLogic::Malloc(sizeof(FQualifierContextDamage) * MAX_DEPTH, 16));
                if (!data) return false;
                for (int32 i = 0; i < stack->num; i++) data[i] = stack->data[i];
                stack->data = data;
                stack->max = MAX_DEPTH;
            }
            stack->data[stack->num++] = context;
            return true;
        }

        void PopDamage() {
            auto* stack = Core::At<Stack<FQualifierContextDamage>*>(DAMAGE_STACK);
            if (stack->num > 0) stack->num--;
        }

        void Broadcast(AOrionGameEventManager* manager, AActor* listener, const AuxContext& other, const wchar_t* tag, const wchar_t* typedTag) {
            if (!listener) return;
            AuxContext aux = other;
            Core::At<void (*)(AuxContext*)>(PUSH_AUX)(&aux);
            Core::At<void (*)(AOrionGameEventManager*, AActor*, FName)>(BROADCAST)(manager, listener, Core::Name(tag));
            Core::At<void (*)(AOrionGameEventManager*, AActor*, FName)>(BROADCAST)(manager, listener, Core::Name(typedTag));
            AuxContext popped{};
            Core::At<void (*)(AuxContext*)>(POP_AUX)(&popped);
        }
    }

    void FireHitSignals(ExecuteParams* params, const DamageResult& r) {
        if (r.total <= 0.0f) return;
        auto* state = Core::GameState<AOrionGameState_MOBA>();
        AOrionGameEventManager* manager = state && IsValidUE4Object(state) ? state->GameEventManager : nullptr;
        if (!manager || !IsValidUE4Object(manager)) return;

        FGameplayEffectSpec* spec = params->ExecutionParams.OwningSpec;
        UAbilitySystemComponent* target = params->ExecutionParams.TargetAbilitySystemComponent.Get();
        UAbilitySystemComponent* source = Core::InstigatorOf(spec->EffectContext);
        if (!target || !source) return;
        const AuxContext targetAux = AuxOf(target), sourceAux = AuxOf(source);
        if (!targetAux.playerState && !sourceAux.playerState) return;  // nobody can listen

        const float maxHealth = MaxHealthOf(target);
        const float startHealth = r.health;
        const float endHealth = (std::max)(0.0f, startHealth - r.healthLoss);
        FQualifierContextDamage context{};
        context.TotalUnmitigatedDamage = r.afterCrit;
        context.TotalMitigatedDamage = r.total;
        context.FinalHealthLost = startHealth - endHealth;
        context.FinalShieldLost = r.shieldLoss;
        context.StartingHealthValue = startHealth;
        context.EndingHealthValue = endHealth;
        context.StartingHealthPCT = maxHealth > 0.0f ? startHealth / maxHealth : 0.0f;
        context.EndingHealthPCT = maxHealth > 0.0f ? endHealth / maxHealth : 0.0f;
        context.LifeStealDone = r.lifeSteal;
        context.DidCrit = r.crit;
        context.MinHealthClampedDamage = r.minHealthClamped;

        SpecContext specContext{ spec, target };
        Core::At<void (*)(SpecContext*)>(PUSH_SPEC)(&specContext);
        if (PushDamage(context)) {
            Broadcast(manager, sourceAux.playerState, targetAux, L"EventKeyword.DamageDealt",
                r.basic ? L"EventKeyword.DamageDealt.Basic" : L"EventKeyword.DamageDealt.Ability");
            Broadcast(manager, targetAux.playerState, sourceAux, L"EventKeyword.DamageTaken",
                r.basic ? L"EventKeyword.DamageTaken.Basic" : L"EventKeyword.DamageTaken.Ability");
            PopDamage();
        }
        SpecContext popped{};
        Core::At<void (*)(SpecContext*)>(POP_SPEC)(&popped);
    }
}
