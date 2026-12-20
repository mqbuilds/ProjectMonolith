#pragma once
#include <string>
#include <unordered_map>

// What the bots do for each team message, by the name of the message's asset. The event in the game's
// data is missing or wrong for several messages (Help Mid carries EnemyMissing), so it is not used.
// No game types in here, so it can be tested without the game.
namespace TeamMessages {
    // The lanes of a kind follow each other: left, middle, right, as the sender sees them.
    enum class Action {
        None, Cancel,
        AttackLeft, AttackMiddle, AttackRight,
        DefendLeft, DefendMiddle, DefendRight, DefendCore,
        Follow, Retreat, OrbPrime
    };

    using Mapping = std::unordered_map<std::string, Action>;

    inline const Mapping& Actions() {
        static const Mapping actions = {
            { "none", Action::None }, { "cancel", Action::Cancel },
            { "attack_left", Action::AttackLeft }, { "attack_middle", Action::AttackMiddle }, { "attack_right", Action::AttackRight },
            { "defend_left", Action::DefendLeft }, { "defend_middle", Action::DefendMiddle }, { "defend_right", Action::DefendRight },
            { "defend_core", Action::DefendCore },
            { "follow", Action::Follow }, { "retreat", Action::Retreat }, { "orb_prime", Action::OrbPrime },
        };
        return actions;
    }

    // Messages that are not in here do nothing.
    inline const Mapping& Standard() {
        static const Mapping standard = {
            { "AlertRetreat", Action::Retreat },
            { "AlertNeedHelp", Action::Follow },
            { "AlertHelp_Left", Action::Follow }, { "AlertHelp_Mid", Action::Follow }, { "AlertHelp_Right", Action::Follow },
            { "AttackLeft", Action::AttackLeft }, { "AttackMiddle", Action::AttackMiddle }, { "AttackRight", Action::AttackRight },
            { "AttackOrbPrime", Action::OrbPrime },
            { "DefendLeftLane", Action::DefendLeft }, { "DefendMiddleLane", Action::DefendMiddle }, { "DefendRightLane", Action::DefendRight },
            { "NotifyFollowMe", Action::Follow }, { "NotifyGroupUp", Action::Follow },
            { "NotifyCancel", Action::Cancel },
        };
        return standard;
    }

    // False for a name that is no action; action is left as it is then.
    inline bool Parse(const std::string& name, Action& action) {
        const auto found = Actions().find(name);
        if (found == Actions().end()) return false;
        action = found->second;
        return true;
    }

    // custom: the player's own choices. What is not in there keeps its standard action.
    inline Action For(const std::string& message, const Mapping& custom) {
        const auto own = custom.find(message);
        if (own != custom.end()) return own->second;
        const auto standard = Standard().find(message);
        return standard != Standard().end() ? standard->second : Action::None;
    }

    inline const char* Name(Action action) {
        for (const auto& entry : Actions()) if (entry.second == action) return entry.first.c_str();
        return "none";
    }
}
