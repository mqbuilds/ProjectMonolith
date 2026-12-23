#include "Engine.h"

#include <unordered_map>

using namespace SDK;

namespace Core {
    namespace {
        constexpr uintptr_t GET_INSTIGATOR_ASC = 0x392290;  // FGameplayEffectContextHandle* -> UAbilitySystemComponent*

        // Where the reference controller sits in each handle (read from the game's own handle destructors).
        constexpr size_t SPEC_CONTROLLER = 0x8;      // FGameplayEffectSpecHandle: object, controller, flag
        constexpr size_t CONTEXT_CONTROLLER = 0x10;  // FGameplayEffectContextHandle: vtable, object, controller

        void* ControllerAt(const void* handle, size_t offset) {
            return *reinterpret_cast<void* const*>(static_cast<const uint8_t*>(handle) + offset);
        }
    }

    FName Name(const std::wstring& name) {
        static std::unordered_map<std::wstring, FName> names;
        auto it = names.find(name);
        if (it == names.end()) it = names.emplace(name, Globals::GetKismetStringLibrary()->Conv_StringToName(name.c_str())).first;
        return it->second;
    }

    bool HasTag(const FGameplayTagContainer& tags, FName tag) {
        for (int32 i = 0; i < tags.GameplayTags.Count(); ++i) {
            const FName& name = tags.GameplayTags[i].TagName;
            if (name.ComparisonIndex == tag.ComparisonIndex && name.Number == tag.Number) return true;
        }
        return false;
    }

    UAbilitySystemComponent* InstigatorOf(const FGameplayEffectContextHandle& context) {
        auto* asc = At<UAbilitySystemComponent* (*)(const FGameplayEffectContextHandle*)>(GET_INSTIGATOR_ASC)(&context);
        return asc && IsValidUE4Object(asc) ? asc : nullptr;
    }

    // The game's reference controllers are not thread safe: vtable, strong count at +8, weak count at +0xC.
    // Slot 0 destroys the object, slot 1 is the deleting destructor of the controller.
    void ReleaseShared(void* controller) {
        if (!controller) return;
        auto* bytes = static_cast<uint8_t*>(controller);
        auto** vtable = *reinterpret_cast<void***>(bytes);
        int32& strong = *reinterpret_cast<int32*>(bytes + 0x8);
        int32& weak = *reinterpret_cast<int32*>(bytes + 0xC);
        if (--strong != 0) return;
        reinterpret_cast<void (*)(void*)>(vtable[0])(controller);
        if (--weak == 0) reinterpret_cast<void (*)(void*, uint32_t)>(vtable[1])(controller, 1);
    }

    OwnedSpec::~OwnedSpec() { ReleaseShared(ControllerAt(&handle, SPEC_CONTROLLER)); }

    OwnedContext::~OwnedContext() { ReleaseShared(ControllerAt(&handle, CONTEXT_CONTROLLER)); }
}
