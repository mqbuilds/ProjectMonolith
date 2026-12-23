#pragma once

// Engine helpers shared by the server's modules.

#include "../SDKv45.hpp"

#include <cstdint>
#include <string>

// Still defined in dllmain.cpp. They move here when their parts of dllmain.cpp move out.
bool IsValidUE4Object(void* ptr);
namespace Globals {
    extern uintptr_t ModuleBase;
    SDK::UWorld* GetGWorld();
    SDK::UKismetStringLibrary* GetKismetStringLibrary();
}
namespace EngineLogic {
    void* Malloc(__int64 size, unsigned int alignment);
}

namespace Core {
    // A function or global of the game, by its offset from the module base.
    template <typename T> T At(uintptr_t offset) { return reinterpret_cast<T>(Globals::ModuleBase + offset); }

    // The FName of a string, looked up once per string. Game thread only.
    SDK::FName Name(const std::wstring& name);

    // Whether the container holds exactly this tag. Parent tags do not match.
    bool HasTag(const SDK::FGameplayTagContainer& tags, SDK::FName tag);

    // The game state of the running match, or nullptr.
    template <typename T> T* GameState() {
        SDK::UWorld* world = Globals::GetGWorld();
        SDK::AGameModeBase* mode = world ? world->AuthorityGameMode : nullptr;
        return mode && IsValidUE4Object(mode) ? reinterpret_cast<T*>(mode->GameState) : nullptr;
    }

    // The ability system that started an effect (the instigator of its context), or nullptr.
    SDK::UAbilitySystemComponent* InstigatorOf(const SDK::FGameplayEffectContextHandle& context);

    // Drops one reference of a TSharedPtr whose reference controller is at this address.
    void ReleaseShared(void* controller);

    // SDK calls return effect handles as raw bytes that hold one reference to a shared object, and nothing
    // releases it. These own such a handle and drop the reference when they go out of scope.
    class OwnedSpec {
    public:
        explicit OwnedSpec(const SDK::FGameplayEffectSpecHandle& handle) : handle(handle) {}
        ~OwnedSpec();
        OwnedSpec(const OwnedSpec&) = delete;
        OwnedSpec& operator=(const OwnedSpec&) = delete;
        SDK::FGameplayEffectSpecHandle& Get() { return handle; }
    private:
        SDK::FGameplayEffectSpecHandle handle;
    };

    class OwnedContext {
    public:
        explicit OwnedContext(const SDK::FGameplayEffectContextHandle& handle) : handle(handle) {}
        ~OwnedContext();
        OwnedContext(const OwnedContext&) = delete;
        OwnedContext& operator=(const OwnedContext&) = delete;
        const SDK::FGameplayEffectContextHandle& Get() const { return handle; }
    private:
        SDK::FGameplayEffectContextHandle handle;
    };
}
