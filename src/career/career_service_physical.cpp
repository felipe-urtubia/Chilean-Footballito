#include "career/career_service.h"
#include "career/season_cup.h"
#include "career/career_runtime.h"
#include "career/player_development.h"
#include "engine/facilities_system.h"
#include "simulation.h"
#include "utils.h"

#include <algorithm>
#include <vector>

using namespace std;

namespace {

void maybeInvokeIdle() {
    if (IdleCallback callback = idleCallback()) {
        callback();
    }
}

}  // namespace
void CareerService::updatePlayerPhysicalState(bool cupWeek) {
    Career& career = career_;
    maybeInvokeIdle();
    for (auto& team : career.allTeams) {
        maybeInvokeIdle();
        healInjuries(team, false);
        if (career.myTeam == &team) {
            const InfrastructureModifiers mods = getModifiersFromFacilities(career.infrastructure.levels);
            for (auto& player : team.players) {
                if (player.injured && mods.injuryRecoverySpeed >= 1.2f && randInt(1, 100) <= 35) {
                    player.injuryWeeks = max(0, player.injuryWeeks - 1);
                    if (player.injuryWeeks == 0) {
                        player.injured = false;
                        player.injuryType.clear();
                    }
                }
                if (mods.playerHappiness > 0) {
                    player.happiness = clampInt(player.happiness + static_cast<int>(mods.playerHappiness) / 3, 1, 99);
                }
            }
            team.trainingFacilityLevel = max(team.trainingFacilityLevel, career.infrastructure.levels.trainingGround);
            team.youthFacilityLevel = max(team.youthFacilityLevel, career.infrastructure.levels.youthAcademy);
            team.stadiumLevel = max(team.stadiumLevel, career.infrastructure.levels.stadium);
        }
        maybeInvokeIdle();
        player_dev::applyWeeklyTrainingPlan(team, cupWeek && season_cup::busyWeek(career,&team));
        maybeInvokeIdle();
    }
}
