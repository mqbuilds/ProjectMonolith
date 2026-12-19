#pragma once

// Decides when a team without players gets an order, and which one. Knows only what the team
// itself could know: who is dead, its own heroes, and enemies at its own towers.
// No game types in here, so it can be tested without the game.
namespace BotCaptain {
    enum class Plan { None, GroupPush, PushAfterFight, Defend, Retreat };   // weakest to strongest

    static const int NO_TOWER = 99;

    struct Lane {
        int enemyTier = NO_TOWER;       // first enemy tower still standing: 1 outer, 2 inner, 3 inhibitor
        int enemyHeroesAtTower = 0;     // at the team's own first standing tower
        int enemyMinionsAtTower = 0;
        int alliesAtTower = 0;
        int alliesInLane = 0;
    };

    struct View {
        float time = 0.0f;              // match time in seconds
        int alive = 0, enemiesAlive = 0;
        int alliesForward = 0;          // allies on the enemy's half of the map
        float averageHealth = 1.0f;     // of the living allies, 0..1
        Lane lanes[3];
    };

    struct State {
        Plan plan = Plan::None;
        int lane = -1;
        float until = 0.0f;
        float nextPush = 0.0f, nextRetreat = 0.0f;
    };

    static const float FIRST_ORDER = 180.0f, FIRST_GROUP_PUSH = 900.0f;

    inline int LaneToPush(const View& v) {
        int best = -1, bestScore = -1;
        for (int i = 0; i < 3; i++) {
            if (v.lanes[i].enemyTier == NO_TOWER) continue;
            const int score = v.lanes[i].alliesInLane * 2 + v.lanes[i].enemyTier;
            if (score > bestScore) { best = i; bestScore = score; }
        }
        return best;
    }

    inline int LaneToDefend(const View& v) {
        int best = -1, bestScore = 0;
        for (int i = 0; i < 3; i++) {
            const Lane& l = v.lanes[i];
            const bool attacked = l.enemyHeroesAtTower >= 2 && l.enemyHeroesAtTower > l.alliesAtTower;
            const bool alone = l.enemyHeroesAtTower == 1 && l.enemyMinionsAtTower >= 5 && l.alliesAtTower == 0;
            const int score = attacked ? 10 * l.enemyHeroesAtTower : alone ? 5 : 0;
            if (score > bestScore) { best = i; bestScore = score; }
        }
        return best;
    }

    // Returns true when a new order should go out: state.plan, state.lane, for `seconds`.
    inline bool Decide(State& state, const View& v, float& seconds) {
        if (v.time < state.until - 120.0f) state = State();     // a new match has started
        if (v.time < FIRST_ORDER || v.alive == 0) return false;
        const Plan running = v.time < state.until ? state.plan : Plan::None;

        Plan plan = Plan::None;
        int lane = -1;
        if (v.enemiesAlive >= v.alive + 2 && v.alliesForward > 0 && v.time >= state.nextRetreat) {
            plan = Plan::Retreat;
            seconds = 12.0f;
        }
        else if (v.enemiesAlive < v.alive + 2 && (lane = LaneToDefend(v)) >= 0) {
            plan = Plan::Defend;
            seconds = 20.0f;
        }
        else if (v.time >= state.nextPush && (lane = LaneToPush(v)) >= 0) {
            if (v.alive >= 3 && v.alive >= v.enemiesAlive + 2) {
                plan = Plan::PushAfterFight;
                seconds = 30.0f;
            }
            else if (v.time >= FIRST_GROUP_PUSH && v.alive >= 4 && v.alive >= v.enemiesAlive && v.averageHealth >= 0.6f) {
                plan = Plan::GroupPush;
                seconds = 40.0f;
            }
        }
        if (plan == Plan::None || plan <= running) return false;

        state.plan = plan;
        state.lane = lane;
        state.until = v.time + seconds;
        if (plan == Plan::Retreat) state.nextRetreat = state.until + 30.0f;
        if (plan == Plan::PushAfterFight) state.nextPush = state.until + 30.0f;
        if (plan == Plan::GroupPush) state.nextPush = state.until + 120.0f;     // time to farm in between
        return true;
    }
}
