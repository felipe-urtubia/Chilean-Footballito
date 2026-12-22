#include "competition/competition.h"
#include "career/match_analysis_store.h"
#include "ai/team_ai.h"
#include "career/career_service.h"
#include "week_match_helpers.h"
#include "career/league_fixture_dates.h"
#include "simulation/match_day.h"
#include "career/career_runtime.h"
#include "career/world_state_service.h"
#include "competition.h"
#include "simulation.h"
#include "utils.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

using namespace std;

namespace {

void maybeInvokeIdle() {
    if (IdleCallback callback = idleCallback()) {
        callback();
    }
}
vector<vector<pair<int, int>>> buildRoundRobinIndexSchedule(int teamCount, bool doubleRound) {
    vector<vector<pair<int, int>>> out;
    if (teamCount < 2) return out;
    vector<int> indices;
    indices.reserve(teamCount + 1);
    for (int i = 0; i < teamCount; ++i) indices.push_back(i);
    if (indices.size() % 2 == 1) indices.push_back(-1);

    int size = static_cast<int>(indices.size());
    int rounds = size - 1;
    for (int round = 0; round < rounds; ++round) {
        vector<pair<int, int>> matches;
        for (int i = 0; i < size / 2; ++i) {
            int a = indices[static_cast<size_t>(i)];
            int b = indices[static_cast<size_t>(size - 1 - i)];
            if (a == -1 || b == -1) continue;
            if (round % 2 == 0) matches.push_back({a, b});
            else matches.push_back({b, a});
        }
        out.push_back(matches);
        int last = indices.back();
        for (int i = size - 1; i > 1; --i) indices[static_cast<size_t>(i)] = indices[static_cast<size_t>(i - 1)];
        indices[1] = last;
    }

    if (doubleRound) {
        int base = static_cast<int>(out.size());
        for (int i = 0; i < base; ++i) {
            vector<pair<int, int>> reverseMatches;
            for (const auto& match : out[static_cast<size_t>(i)]) {
                reverseMatches.push_back({match.second, match.first});
            }
            out.push_back(reverseMatches);
        }
    }
    return out;
}

}  // namespace

static vector<vector<pair<int, int>>> footballitoGroupRounds1423(
    int teamCount, int split, bool doubleRound
) {
    // FOOTBALLITO_GROUP_HISTORY_1423
    const auto north =
        buildRoundRobinIndexSchedule(split, doubleRound);

    const auto south =
        buildRoundRobinIndexSchedule(teamCount - split, doubleRound);

    vector<vector<pair<int, int>>> schedule;

    const size_t rounds = max(north.size(), south.size());

    for (size_t week = 0; week < rounds; ++week) {
        vector<pair<int, int>> games;

        if (week < north.size()) {
            games.insert(
                games.end(),
                north[week].begin(),
                north[week].end()
            );
        }

        if (week < south.size()) {
            for (const auto& match : south[week]) {
                games.push_back({
                    match.first + split,
                    match.second + split
                });
            }
        }

        schedule.push_back(games);
    }

    return schedule;
}
void CareerService::simulateBackgroundDivisionWeek(const string& divisionId, int throughDay, bool closeWeek,
                                                    match_day::Round* liveRound) {
    Career& career = career_;
    if (divisionId.empty() || divisionId == career.activeDivision) return;
    vector<Team*> teams = career.getDivisionTeams(divisionId);
    if (teams.size() < 2) return;
    const CompetitionConfig& rules = getCompetitionConfig(divisionId);
    const int split = rules.groups.groupSize;

    const bool groupStage =
        competitionUsesGroupStage(
            divisionId, static_cast<int>(teams.size())
        ) &&
        split > 0 &&
        split < static_cast<int>(teams.size());

    if (!groupStage) {
        sort(teams.begin(), teams.end(), [](Team* left, Team* right) {
            if (left->tiebreakerSeed != right->tiebreakerSeed)
                return left->tiebreakerSeed < right->tiebreakerSeed;
            return left->name < right->name;
        });
    }

    // En grupos, conservar el orden oficial usado por Career::buildRegionalGroups.
    auto schedule = groupStage
        ? footballitoGroupRounds1423(
              static_cast<int>(teams.size()),
              split,
              rules.groups.doubleRoundRobin
          )
        : buildRoundRobinIndexSchedule(
              static_cast<int>(teams.size()), true
          );
    int round = career.currentWeek - 1;
    if (round < 0 || round >= static_cast<int>(schedule.size())) return;

    int headlineMargin = -1;
    string headline;
    const auto& fixtures = schedule[static_cast<size_t>(round)];
    for (size_t i = 0; i < fixtures.size(); ++i) {
        const auto& match = fixtures[i];
        maybeInvokeIdle();
        Team* home = teams[static_cast<size_t>(match.first)];
        Team* away = teams[static_cast<size_t>(match.second)];
        const int day=footballito_calendar::leagueMatchDay(career,career.currentWeek,i,fixtures.size(),*home,*away);
        if (day > throughDay) continue;
        const auto* played = footballito_calendar::leagueResult(career,career.currentWeek,*home,*away);
        if (!played) {
            team_ai::prepareFormations(career,*home,*away);
            const auto kickoff=footballito_calendar::kickoff(career.currentSeason,career.currentWeek,home->name);
            footballito_calendar::MatchRotation homeRotation(career,*home,kickoff);
            footballito_calendar::MatchRotation awayRotation(career,*away,kickoff);
            const auto homeBans=career_week_matches::matchSuspensions(*home);
            const auto awayBans=career_week_matches::matchSuspensions(*away);
            const auto result = playMatch(&career, *home, *away, false, false);
            career_week_matches::serveMatchSuspensions(*home,homeBans);
            career_week_matches::serveMatchSuspensions(*away,awayBans);
            if (liveRound && day == liveRound->weekday) liveRound->record(*home,*away,result);
            career_match_analysis::storeMatchAnalysis(career,*home,*away,result,false);
            played = &career.worldMatchHistory.back();
        }
        if (!closeWeek) continue;
        int margin = abs(played->homeGoals - played->awayGoals);
        if (margin > headlineMargin) {
            headlineMargin = margin;
            headline = home->name + " " + to_string(played->homeGoals) + "-" + to_string(played->awayGoals) + " " +
                       away->name;
        }
    }
    // Las noticias, decisiones de directiva y promociones se procesan una sola vez.
    if (!closeWeek) return;

    LeagueTable table;
    table.title = divisionDisplay(divisionId);
    table.ruleId = divisionId;
    for (Team* team : teams) table.addTeam(team);
    table.sortTable();
    Team* leader = table.teams.empty() ? nullptr : table.teams.front();
    Team* bottom = table.teams.empty() ? nullptr : table.teams.back();

    if (!headline.empty() && (career.currentWeek % 4 == 0 || headlineMargin >= 3)) {
        string news = "[Mundo] " + divisionDisplay(divisionId) + ": " + headline;
        if (leader) news += " | Lider " + leader->name + " (" + to_string(leader->points) + " pts)";
        career.addNews(news);
    }
    if (leader && randInt(1, 100) <= world_state_service::worldRuleValue("background_leader_story_chance", 14)) {
        career.addNews("[Mundo] " + divisionDisplay(divisionId) + ": " + leader->name +
                       " instala una historia de temporada con estilo " + leader->clubStyle + ".");
    }
    if (bottom && randInt(1, 100) <= world_state_service::worldRuleValue("background_pressure_story_chance", 10)) {
        career.addNews("[Mundo] " + divisionDisplay(divisionId) + ": crece la presion en " + bottom->name +
                       " por su mala racha.");
    }
    if (bottom && randInt(1, 100) <= world_state_service::worldRuleValue("background_manager_review_chance", 8)) {
        ensureTeamIdentity(*bottom);
        bottom->morale = clampInt(bottom->morale - 3, 0, 100);
        bottom->jobSecurity = clampInt(bottom->jobSecurity - 6, 5, 92);
        career.addNews("[Mundo] " + divisionDisplay(divisionId) + ": " + bottom->name +
                       " entra en revision de banquillo tras otra semana bajo presion con " + bottom->headCoachName + ".");
    }
    if (leader && leader->youthFacilityLevel + leader->youthCoach >= 130 && randInt(1, 100) <= world_state_service::worldRuleValue("background_youth_promotion_chance", 12)) {
        const int maxSquad = getCompetitionConfig(divisionId).maxSquadSize;
        if (maxSquad <= 0 || static_cast<int>(leader->players.size()) < maxSquad) {
            const string youthPosition = leader->goalsAgainst > leader->goalsFor ? "DEF" : "MED";
            Player promoted = makeRandomPlayer(youthPosition,
                                               max(40, leader->getAverageSkill() - 18),
                                               max(leader->getAverageSkill() - 4, 45),
                                               17,
                                               19);
            promoted.potential = clampInt(promoted.skill + randInt(8, 16), promoted.skill, 95);
            promoted.contractWeeks = 156;
            promoted.wage = max(2500LL, promoted.wage / 2);
            leader->addPlayer(promoted);
            career.addNews("[Mundo] " + divisionDisplay(divisionId) + ": " + leader->name +
                           " promociona al juvenil " + promoted.name + ".");
        }
    }
    if (leader && randInt(1, 100) <= world_state_service::worldRuleValue("background_injury_story_chance", 8)) {
        Player* keyPlayer = nullptr;
        for (auto& player : leader->players) {
            if (player.injured) continue;
            if (!keyPlayer || player.skill > keyPlayer->skill) keyPlayer = &player;
        }
        if (keyPlayer) {
            keyPlayer->injured = true;
            keyPlayer->injuryType = randInt(0, 1) == 0 ? "Sobrecarga" : "Muscular";
            keyPlayer->injuryWeeks = randInt(1, 3);
            keyPlayer->injuryHistory++;
            career.addNews("[Mundo] " + divisionDisplay(divisionId) + ": " + leader->name +
                           " pierde por lesion a " + keyPlayer->name + " durante " +
                           to_string(keyPlayer->injuryWeeks) + " semana(s).");
        }
    }
}
