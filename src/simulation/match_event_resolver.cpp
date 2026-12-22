#include "simulation/match_event_resolver.h"
#include "engine/player_identity.h"

#include "simulation/match_engine_internal.h"
#include "utils/utils.h"

#include <algorithm>

using namespace std;

namespace {

int weightedCandidate(const Team& team,
                      const vector<int>& xi,
                      bool attackersOnly,
                      bool creatorsOnly,
                      const vector<int>& involvement) {
    vector<pair<int, int>> weighted;
    for (int idx : xi) {
        if (idx < 0 || idx >= static_cast<int>(team.players.size())) continue;
        const Player& player = team.players[static_cast<size_t>(idx)];
        const string pos = normalizePosition(player.position);
        const string role = match_internal::compactToken(player.role);
        const int share = idx < static_cast<int>(involvement.size()) ? involvement[idx] : 100;
        if (attackersOnly && pos == "ARQ") continue;
        if (creatorsOnly) {
            if (!(pos == "MED" || role == "enganche" || role == "organizador" || role == "interior")) continue;
        } else if (attackersOnly && pos == "DEF" && role != "carrilero" && share <= 100) {
            continue;
        }
        int weight = player.attack * 4 + player.currentForm * 2 + player.skill * 2 + player.consistency;
        if (pos == "DEL") weight += 40;
        if (role == "poacher" || role == "objetivo") weight += 25;
        if (role == "enganche" || role == "organizador") weight += creatorsOnly ? 35 : 10;
        if (playerHasTrait(player, "Competidor")) weight += 12;
        if (playerHasTrait(player, "Llega al area")) weight += 8;
        if (player.injured) weight /= 2;
        if (share != 100) weight = weight * share / 100;
        weighted.push_back({idx, max(1, weight)});
    }
    if (weighted.empty()) return xi.empty() ? -1 : xi.front();

    int total = 0;
    for (const auto& entry : weighted) total += entry.second;
    int pick = randInt(1, max(1, total));
    for (const auto& entry : weighted) {
        pick -= entry.second;
        if (pick <= 0) return entry.first;
    }
    return weighted.back().first;
}

int goalkeeperIndex(const Team& team, const vector<int>& xi) {
    int bestIdx = -1;
    int bestScore = -1;
    for (int idx : xi) {
        if (idx < 0 || idx >= static_cast<int>(team.players.size())) continue;
        const Player& player = team.players[static_cast<size_t>(idx)];
        int score = player.defense * 3 + player.skill * 2 + player.currentForm + player.consistency;
        if (normalizePosition(player.position) == "ARQ") score += 60;
        if (score > bestScore) {
            bestIdx = idx;
            bestScore = score;
        }
    }
    return bestIdx;
}

double clampProbability(double value) {
    return clampValue(value, 0.02, 0.66);
}

}  // namespace

namespace match_event_resolver {

ChanceResolutionOutput resolveChance(const Team& attacking,
                                     const Team& defending,
                                     const vector<int>& attackingXI,
                                     const vector<int>& defendingXI,
                                     const ChanceResolutionInput& input,
                                     const vector<int>& involvement) {
    ChanceResolutionOutput output;
    output.shooterIndex = weightedCandidate(attacking, attackingXI, true, false, involvement);
    output.assisterIndex = weightedCandidate(attacking, attackingXI, false, true, involvement);
    using Restart = ChanceResolutionInput::Restart;
    const bool penalty = input.restart==Restart::Penalty;
    const bool direct = penalty || input.restart==Restart::FreeKick;
    if (direct) {
        const int taker=player_identity::kicker(attacking,attackingXI,
                                               penalty ? attacking.penaltyTaker : attacking.freeKickTaker);
        if (taker>=0) output.shooterIndex=taker;
        output.assisterIndex=-1;
    } else if (input.restart==Restart::Corner) {
        output.assisterIndex=player_identity::kicker(attacking,attackingXI,attacking.cornerTaker);
        if (output.shooterIndex==output.assisterIndex) {
            for (int i:attackingXI) {
                if (i>=0 && i<static_cast<int>(attacking.players.size()) && i!=output.assisterIndex &&
                    attacking.players[i].position!="ARQ") { output.shooterIndex=i; break; }
            }
        }
    }

    const Player* shooter = (output.shooterIndex >= 0 && output.shooterIndex < static_cast<int>(attacking.players.size()))
                                ? &attacking.players[static_cast<size_t>(output.shooterIndex)]
                                : nullptr;
    const Player* assister = (output.assisterIndex >= 0 && output.assisterIndex < static_cast<int>(attacking.players.size()) &&
                              output.assisterIndex != output.shooterIndex)
                                 ? &attacking.players[static_cast<size_t>(output.assisterIndex)]
                                 : nullptr;
    const int keeperIdx = goalkeeperIndex(defending, defendingXI);
    const Player* keeper = (keeperIdx >= 0 && keeperIdx < static_cast<int>(defending.players.size()))
                               ? &defending.players[static_cast<size_t>(keeperIdx)]
                               : nullptr;

    const string attackerName = shooter ? shooter->name : attacking.name;
    // FOOTBALLITO_XG_BALANCE_1454Q12A
    // Keep the original exact quality for automatic matches.
    const double baselineQuality = clampValue(input.chanceQuality, 0.05, input.bigChance ? 0.54 : 0.34);
    // Empirical calibration from three interactive matches: 35.5 xG in 89 shots.
    // Preserve relative chance quality, but avoid around 12 xG per match.
    const double quality = penalty ? 0.76 : input.calibrateInteractiveGoals
        ? baselineQuality * 0.25
        : baselineQuality;
    output.expectedGoals = quality;

    const double finishing = direct && shooter ? shooter->setPieceSkill : shooter ? (shooter->attack * 0.44 + shooter->skill * 0.18 + shooter->currentForm * 0.16 +
                                        shooter->consistency * 0.10 + shooter->bigMatches * 0.12)
                                     : 55.0;
    const double goalkeeper = keeper ? (keeper->defense * 0.52 + keeper->skill * 0.28 + keeper->currentForm * 0.12 +
                                        keeper->consistency * 0.08)
                                     : 48.0;
    const double fatiguePenalty = shooter ? max(0, 60 - shooter->fitness) / 150.0 : 0.0;
    const double onTargetProbability = penalty ? 0.92 :
        clampProbability(0.20 + quality * 0.52 + finishing / 360.0 + input.finishingSupport * 0.10 -
                         input.defensivePressure * 0.10 - input.goalkeeperQuality * 0.05 - fatiguePenalty);
    // FOOTBALLITO_GOAL_SCOPING_1454Q11D
    // Solo se recalibra el modo interactivo. La rama automatica utiliza
    // exactamente la expresion de siempre, sin sorteos RNG adicionales.
    const double goalProbability = penalty
        ? clampValue(0.82 + (finishing-goalkeeper)/350.0 - fatiguePenalty*0.25,0.55,0.96)
        : input.calibrateInteractiveGoals
        ? clampProbability(
            quality * clampValue(
                1.0 + (finishing - goalkeeper) / 500.0 - fatiguePenalty * 0.30,
                0.80, 1.20) / max(0.05, onTargetProbability))
        : clampProbability(0.02 + quality * 0.40 + finishing / 410.0 + input.finishingSupport * 0.08 -
                           goalkeeper / 255.0 - input.defensivePressure * 0.12 -
                           input.goalkeeperQuality * 0.05 - fatiguePenalty + (input.bigChance ? 0.06 : 0.0));

    output.attemptEvent.minute = input.minute;
    output.attemptEvent.teamName = attacking.name;
    output.attemptEvent.playerName = attackerName;
    output.attemptEvent.shooterIndex = shooter ? output.shooterIndex : -1;
    output.attemptEvent.assisterIndex = assister ? output.assisterIndex : -1;
    output.attemptEvent.type = input.bigChance ? MatchEventType::BigChance : MatchEventType::Shot;
    output.attemptEvent.zone = input.zone;
    output.attemptEvent.description = attackerName +
                                      (input.bigChance ? " queda frente al arco." : " encuentra linea de tiro.");
    if (direct) output.attemptEvent.description = attackerName +
        (penalty ? " lanza el penal." : " remata de tiro libre.");
    output.attemptEvent.impact.homeExpectedGoalsDelta = input.attackingTeamIsHome ? quality : 0.0;
    output.attemptEvent.impact.awayExpectedGoalsDelta = input.attackingTeamIsHome ? 0.0 : quality;
    output.attemptEvent.impact.homeShotsDelta = input.attackingTeamIsHome ? 1 : 0;
    output.attemptEvent.impact.awayShotsDelta = input.attackingTeamIsHome ? 0 : 1;

    output.onTarget = rand01() <= onTargetProbability;
    if (output.onTarget) {
        if (input.attackingTeamIsHome) output.attemptEvent.impact.homeShotsOnTargetDelta = 1;
        else output.attemptEvent.impact.awayShotsOnTargetDelta = 1;
    }

    MatchEvent resolution;
    resolution.minute = input.minute;
    resolution.teamName = attacking.name;
    resolution.playerName = attackerName;
    resolution.zone = input.zone;
    resolution.shooterIndex = output.attemptEvent.shooterIndex;
    resolution.assisterIndex = output.attemptEvent.assisterIndex;

    if (output.onTarget && rand01() <= goalProbability) {
        output.scored = true;
        resolution.type = MatchEventType::Goal;
        resolution.description = attackerName + " define con precision";
        if (assister) resolution.description += " tras pase de " + assister->name;
        if (input.attackingTeamIsHome) resolution.impact.homeGoalsDelta = 1;
        else resolution.impact.awayGoalsDelta = 1;
    } else if (output.onTarget) {
        resolution.type = MatchEventType::Save;
        resolution.teamName = defending.name;
        resolution.playerName = keeper ? keeper->name : attackerName;
        resolution.description = keeper ? keeper->name + " responde y evita el gol" : "el portero contiene el remate";
    } else {
        resolution.type = MatchEventType::Miss;
        resolution.description = attackerName + " no logra direccionar bien el remate";
    }
    output.outcomeEvents.push_back(resolution);

    // FOOTBALLITO_CORNERS_1454Q12C: normalizar corners solo en Match Center.
    // Mismo calculo original y mismo consumo RNG en las ligas automaticas.
    const double baseCornerProbability = (input.bigChance ? 0.28 : 0.18) +
        max(0.0, input.attackingEdge) * 0.01;
    const bool cornerLikely = !output.scored &&
        (rand01() <= (input.calibrateInteractiveGoals
            ? baseCornerProbability * 0.50 : baseCornerProbability));
    if (cornerLikely) {
        output.wonCorner = true;
        MatchEvent corner;
        corner.minute = input.minute + 1;
        corner.teamName = attacking.name;
        corner.type = MatchEventType::Corner;
        corner.zone = input.zone;
        const int taker = player_identity::kicker(attacking,attackingXI,attacking.cornerTaker);
        if (taker>=0) corner.playerName=attacking.players[taker].name;
        corner.description = taker>=0 ? corner.playerName + " prepara el córner" : attacking.name + " fuerza un córner";
        if (input.attackingTeamIsHome) corner.impact.homeCornersDelta = 1;
        else corner.impact.awayCornersDelta = 1;
        output.outcomeEvents.push_back(corner);
    }

    return output;
}

}  // namespace match_event_resolver
