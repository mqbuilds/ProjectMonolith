#pragma once

// The damage execution the game build is missing: UOrionDamage and UOrionExecute have an empty
// Execute_Implementation, so the server hooks it and runs this instead.

namespace SDK {
    class UOrionDamage;
    namespace Params { struct GameplayEffectExecutionCalculation_Execute; }
}

namespace Damage {
    // Calculates the hit, writes the health and shield changes to the execution output, gives the attacker its
    // lifesteal, shield and mana, tells listening cards and abilities about the hit and sends the damage numbers.
    void DoDamagePipeline(SDK::UOrionDamage* damageObject, SDK::Params::GameplayEffectExecutionCalculation_Execute* params);
}
