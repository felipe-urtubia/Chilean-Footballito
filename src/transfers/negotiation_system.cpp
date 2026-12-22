#include "transfers/negotiation_system.h"

#include "career/career_reports.h"
#include "engine/manager_stress.h"
#include "utils.h"

#include <algorithm>
#include <sstream>

using namespace std;

double negotiationFeeFactor(NegotiationProfile profile) {
    switch (profile) {
        case NegotiationProfile::Safe: return 1.08;
        case NegotiationProfile::Balanced: return 1.00;
        case NegotiationProfile::Aggressive: return 0.93;
    }
    return 1.00;
}

double negotiationWageFactor(NegotiationProfile profile) {
    switch (profile) {
        case NegotiationProfile::Safe: return 1.12;
        case NegotiationProfile::Balanced: return 1.00;
        case NegotiationProfile::Aggressive: return 0.95;
    }
    return 1.00;
}

double negotiationClauseFactor(NegotiationProfile profile) {
    switch (profile) {
        case NegotiationProfile::Safe: return 2.30;
        case NegotiationProfile::Balanced: return 2.00;
        case NegotiationProfile::Aggressive: return 1.70;
    }
    return 2.00;
}

string negotiationLabel(NegotiationProfile profile) {
    switch (profile) {
        case NegotiationProfile::Safe: return "Segura";
        case NegotiationProfile::Balanced: return "Balanceada";
        case NegotiationProfile::Aggressive: return "Agresiva";
    }
    return "Balanceada";
}

string promiseLabel(NegotiationPromise promise) {
    switch (promise) {
        case NegotiationPromise::None: return "Sin promesa";
        case NegotiationPromise::Starter: return "Titular";
        case NegotiationPromise::Rotation: return "Rotacion";
        case NegotiationPromise::Prospect: return "Proyecto";
    }
    return "Sin promesa";
}

double promiseWageFactor(NegotiationPromise promise) {
    switch (promise) {
        case NegotiationPromise::None: return 1.00;
        case NegotiationPromise::Starter: return 1.08;
        case NegotiationPromise::Rotation: return 1.03;
        case NegotiationPromise::Prospect: return 0.97;
    }
    return 1.00;
}

int promiseContractWeeks(NegotiationPromise promise, int currentWeeks) {
    switch (promise) {
        case NegotiationPromise::None: return max(104, currentWeeks);
        case NegotiationPromise::Starter: return max(124, currentWeeks + 26);
        case NegotiationPromise::Rotation: return max(104, currentWeeks + 12);
        case NegotiationPromise::Prospect: return max(156, currentWeeks + 52);
    }
    return max(104, currentWeeks);
}

int desiredStartsForPromise(NegotiationPromise promise, const Player& player) {
    switch (promise) {
        case NegotiationPromise::None: return player.desiredStarts;
        case NegotiationPromise::Starter: return 4;
        case NegotiationPromise::Rotation: return 2;
        case NegotiationPromise::Prospect: return (player.age <= 21) ? 2 : 1;
    }
    return player.desiredStarts;
}

int promisedRoleProgress(const Player& player) {
    if (player.promisedRole == "Titular") return max(0, player.startsThisSeason);
    if (player.promisedRole == "Rotacion" || player.promisedRole == "Proyecto") {
        // Las titularidades también son apariciones; el máximo mantiene compatibilidad
        // con carreras antiguas que aún no guardaban el contador de PJ.
        return max(0, max(player.matchesPlayed, player.startsThisSeason));
    }
    return 0;
}

int promisedRoleTarget(const Player& player, int currentWeek) {
    const int week = max(0, currentWeek);
    if (player.promisedRole == "Titular") return max(2, week * 2 / 3);
    if (player.promisedRole == "Rotacion") return max(1, week / 3);
    if (player.promisedRole == "Proyecto") return max(1, week / 4);
    return 0;
}

int promisedRoleMinutesProgress(const Player& player) {
    if (player.minutesThisSeason > 0) return max(0, player.minutesThisSeason);
    const int progress = promisedRoleProgress(player);
    return progress * (player.promisedRole == "Titular" ? 90 : 30);
}

int promisedRoleMinutesTarget(const Player& player, int currentWeek) {
    const int target = promisedRoleTarget(player, currentWeek);
    return target * (player.promisedRole == "Titular" ? 90 : 30);
}

int promisedRoleFulfillmentPercent(const Player& player, int currentWeek) {
    const int target = promisedRoleMinutesTarget(player, currentWeek);
    if (target <= 0) return 100;
    return clampInt(promisedRoleMinutesProgress(player) * 100 / target, 0, 100);
}

string promisedRoleStatus(const Player& player, int currentWeek) {
    if (player.promisedRole.empty() || player.promisedRole == "Sin promesa") {
        return "Sin promesa";
    }
    const int progress = promisedRoleMinutesProgress(player);
    const int target = promisedRoleMinutesTarget(player, currentWeek);
    const int percent = promisedRoleFulfillmentPercent(player, currentWeek);
    const string metric = "minutos";
    return player.promisedRole + " · " + to_string(progress) + "/" + to_string(target) +
           " " + metric + " (" + to_string(percent) + "%)";
}

string personalityLabel(const Player& player) {
    if (playerHasTrait(player, "Lider")) return "Lider";
    if (player.professionalism >= 75 && player.ambition >= 60) return "Competitivo";
    if (player.ambition >= 75 && player.happiness < 50) return "Inquieto";
    if (player.professionalism <= 45) return "Irregular";
    return "Estable";
}

vector<const Player*> dressingRoomLeaders(const Team& team) {
    vector<const Player*> leaders;
    for (const auto& player : team.players) {
        if (player.leadership >= 72 || playerHasTrait(player, "Lider")) {
            leaders.push_back(&player);
        }
    }
    sort(leaders.begin(), leaders.end(), [](const Player* left, const Player* right) {
        if (left->leadership != right->leadership) return left->leadership > right->leadership;
        if (left->chemistry != right->chemistry) return left->chemistry > right->chemistry;
        return left->name < right->name;
    });
    if (leaders.size() > 3) leaders.resize(3);
    return leaders;
}

string dressingRoomClimate(const Team& team) {
    int unhappy = 0;
    int leaders = 0;
    int totalChemistry = 0;
    for (const auto& player : team.players) {
        totalChemistry += player.chemistry;
        if (player.happiness <= 40 || player.wantsToLeave) unhappy++;
        if (player.leadership >= 72 || playerHasTrait(player, "Lider")) leaders++;
    }
    int avgChemistry = team.players.empty() ? 50 : totalChemistry / static_cast<int>(team.players.size());
    if (unhappy >= 4 || avgChemistry <= 42) return "Tenso";
    if (leaders >= 3 && avgChemistry >= 62 && team.morale >= 58) return "Fuerte";
    if (team.morale <= 38 || unhappy >= 2) return "Inestable";
    return "Estable";
}

bool promiseAtRisk(const Player& player, int currentWeek) {
    const int target = promisedRoleMinutesTarget(player, currentWeek);
    const int progress = promisedRoleMinutesProgress(player);
    if (player.promisedRole == "Titular") return progress + 180 < target;
    if (player.promisedRole == "Rotacion") return progress + 30 < target;
    if (player.promisedRole == "Proyecto") return player.age <= 22 && progress < target;
    return false;
}

int promisesAtRisk(const Team& team, int currentWeek) {
    int total = 0;
    for (const auto& player : team.players) {
        if (promiseAtRisk(player, currentWeek)) total++;
    }
    return total;
}

void applyNegotiatedPromise(Player& player, NegotiationPromise promise) {
    if (promise == NegotiationPromise::None) {
        player.promisedRole = "Sin promesa";
        player.promisedPosition = normalizePosition(player.position);
        player.desiredStarts = 1;
        return;
    }
    player.promisedRole = promiseLabel(promise);
    player.promisedPosition = normalizePosition(player.position);
    player.desiredStarts = max(player.desiredStarts, desiredStartsForPromise(promise, player));
    player.wantsToLeave = false;
    player.happiness = clampInt(player.happiness + (promise == NegotiationPromise::Starter ? 5 : 3), 1, 99);
    player.moraleMomentum = clampInt(player.moraleMomentum + (promise == NegotiationPromise::Starter ? 3 : 2), -25, 25);
}

long long estimatedAgentFee(const Player& player, long long transferFee) {
    return max(10000LL, max(transferFee / 20, player.value / 15));
}

long long wageDemandFor(const Player& player) {
    long long performancePremium = static_cast<long long>(player.currentForm) * 60 +
                                   static_cast<long long>(player.bigMatches) * 40 +
                                   static_cast<long long>(player.consistency) * 30;
    performancePremium += static_cast<long long>(player.leadership) * 20;
    performancePremium += static_cast<long long>(max(0, player.potential - player.skill)) * 55;
    performancePremium -= static_cast<long long>(player.injuryProneness) * 18;
    return max(player.wage, static_cast<long long>(player.skill) * 170 + player.potential * 25 + performancePremium);
}

int agentDifficulty(const Player& player) {
    int difficulty = 38 + player.ambition / 2 + max(0, 60 - player.professionalism) / 2;
    difficulty += max(0, 55 - player.discipline) / 3;
    difficulty -= max(0, player.adaptation - 65) / 8;
    if (player.wantsToLeave) difficulty -= 6;
    if (playerHasTrait(player, "Caliente")) difficulty += 8;
    if (playerHasTrait(player, "Lider")) difficulty += 3;
    if (playerHasTrait(player, "Competidor")) difficulty += 4;
    if (player.personality == "Temperamental") difficulty += 5;
    if (player.personality == "Profesional") difficulty -= 3;
    return clampInt(difficulty, 20, 90);
}

int squadCompetitionAtRole(const Team& team, const Player& target) {
    int competition = 0;
    for (const auto& mate : team.players) {
        if (mate.name == target.name) continue;
        if (positionFitScore(mate, target.position) < 70) continue;
        if (mate.skill >= target.skill - 3) competition++;
    }
    return competition;
}

long long rivalrySurcharge(const Team& buyer, const Team& seller, long long baseFee) {
    if (!areRivalClubs(buyer, seller)) return 0;
    return max(25000LL, baseFee / 8);
}

int clubAppealScore(const Career& career, const Team& team) {
    int score = teamPrestigeScore(team);
    score += clampInt(career.managerReputation / 3, 0, 25);
    if (team.division == "primera division") score += 8;
    else if (team.division == "primera b") score += 4;
    score += clampInt(team.fanBase / 6, 0, 14);
    score += clampInt(team.trainingFacilityLevel * 2 + team.youthFacilityLevel, 0, 14);
    score += clampInt(team.performanceAnalyst / 12 + team.assistantCoach / 14, 0, 10);
    return clampInt(score, 20, 99);
}

ClubAppealFactors buildClubAppealFactors(const Career& career, const Team& team) {
    return {clubAppealScore(career, team), dressingRoomClimate(team), promisesAtRisk(team, career.currentWeek)};
}

static int projectAppealAdjustment(const ClubAppealFactors& factors, const Team& buyer, const Player& player) {
    int adjustment = 0;
    if (factors.climate == "Fuerte") adjustment += 5;
    else if (factors.climate == "Tenso") adjustment -= 6;
    if (factors.promiseRiskCount >= 2) adjustment -= 4;
    if (buyer.youthIdentity == "Cantera estructurada" && player.age <= 21) adjustment += 7;
    if (buyer.transferPolicy == "Cantera y valor futuro" && player.age <= 22) adjustment += 5;
    if (player.adaptation >= 72) adjustment += 3;
    if (player.personality == "Profesional") adjustment += 2;
    if (player.personality == "Temperamental" && factors.climate != "Fuerte") adjustment -= 4;
    if (buyer.headCoachStyle == "Intensidad" && playerHasTrait(player, "Presiona")) adjustment += 4;
    if (buyer.clubStyle == "Ataque por bandas" &&
        (normalizePosition(player.position) == "DEF" || normalizePosition(player.position) == "DEL")) {
        adjustment += 3;
    }
    if (buyer.clubStyle == "Bloque ordenado" && normalizePosition(player.position) == "DEF") adjustment += 3;
    if (buyer.jobSecurity < 40) adjustment -= 3;
    return adjustment;
}

bool playerRejectsMove(const Career& career,
                       const Team& buyer,
                       const Team& seller,
                       const Player& player,
                       NegotiationPromise promise,
                       string& reason) {
    return playerRejectsMove(buildClubAppealFactors(career, buyer), buyer, seller, player, promise, reason);
}

bool playerRejectsMove(const ClubAppealFactors& factors,
                       const Team& buyer,
                       const Team& seller,
                       const Player& player,
                       NegotiationPromise promise,
                       string& reason) {
    int appeal = factors.score + projectAppealAdjustment(factors, buyer, player);
    int threshold = teamPrestigeScore(seller) + player.ambition / 4 + agentDifficulty(player) / 6;
    if (promise == NegotiationPromise::Starter) appeal += 8;
    else if (promise == NegotiationPromise::Rotation) appeal += 3;
    else if (promise == NegotiationPromise::Prospect && player.age <= 21) appeal += 5;
    const int competition = squadCompetitionAtRole(buyer, player);
    if (competition >= 3 && promise != NegotiationPromise::Starter) {
        threshold += 8;
    }
    if (buyer.debt > buyer.sponsorWeekly * 18) threshold += 4;
    if (appeal >= threshold) return false;

    if (teamPrestigeScore(buyer) + 4 < teamPrestigeScore(seller)) {
        reason = player.name + " rechaza la propuesta por la diferencia de reputacion entre clubes.";
    } else if (competition >= 3) {
        reason = player.name + " no ve claro el espacio competitivo sin una promesa mas fuerte.";
    } else if (factors.climate == "Tenso") {
        reason = player.name + " detecta un vestuario inestable y pide mas garantias antes de aceptar.";
    } else {
        reason = "El agente de " + player.name + " considera insuficiente el proyecto deportivo.";
    }
    return true;
}

bool renewalNeedsStrongerPromise(const Player& player, NegotiationPromise promise, int currentWeek) {
    if (!promiseAtRisk(player, currentWeek)) return false;
    if (player.promisedRole == "Titular" && promise != NegotiationPromise::Starter) return true;
    if (player.promisedRole == "Rotacion" && promise == NegotiationPromise::None) return true;
    if (player.promisedRole == "Proyecto" && promise == NegotiationPromise::None && player.age <= 22) return true;
    return false;
}

namespace {

// Apply manager stress modifier to negotiation calculations
// High stress: manager makes poor decisions (accepts worse deals)
// Low stress: manager drives harder bargains
double getStressNegotiationModifier(const ManagerStressState& stress) {
    if (stress.stressLevel > 80) return 1.08;  // Very stressed: accepts 8% worse deals
    if (stress.stressLevel > 65) return 1.05;  // Stressed: accepts 5% worse deals
    if (stress.stressLevel > 50) return 1.02;  // Moderately stressed: slightly worse
    if (stress.stressLevel < 25) return 0.97;  // Very calm: negotiates better (-3%)
    if (stress.stressLevel < 40) return 0.99;  // Calm: negotiates slightly better
    return 1.00;  // Normal range
}

long long moveTowards(long long from, long long to, double ratio) {
    if (from >= to) return from;
    return from + static_cast<long long>((to - from) * ratio + 0.5);
}

void pushRound(NegotiationState& state, const string& line) {
    state.round++;
    state.roundSummaries.push_back("R" + to_string(state.round) + ": " + line);
}

int competitionPressureScore(const Career& career, const Team& buyer, const Team& seller, const Player& player) {
    int score = max(0, player.skill - buyer.getAverageSkill() + 6);
    score += max(0, player.potential - 78) / 2;
    score += max(0, teamPrestigeScore(seller) - teamPrestigeScore(buyer) + 6) / 2;
    score += clampInt(career.managerReputation / 10, 0, 8);
    score += player.ambition / 12;
    return clampInt(score, 0, 40);
}

long long transferExpectation(const Team& buyer,
                              const Team& seller,
                              const Player& player,
                              bool competingClubPresent,
                              const ManagerStressState& stress) {
    long long expectation = max(player.value, player.releaseClause * 65 / 100);
    if (player.contractWeeks <= 20) expectation = expectation * 92 / 100;
    if (player.wantsToLeave) expectation = expectation * 90 / 100;
    expectation += rivalrySurcharge(buyer, seller, expectation);
    if (competingClubPresent) expectation += max(15000LL, expectation / 10);
    
    // Apply manager stress: stressed managers willing to pay more
    double stressModifier = getStressNegotiationModifier(stress);
    expectation = static_cast<long long>(expectation * stressModifier);
    
    return expectation;
}

long long transferThreshold(long long expectation, const Player& player) {
    long long threshold = expectation * 96 / 100;
    if (player.contractWeeks <= 20) threshold = expectation * 90 / 100;
    if (player.wantsToLeave) threshold = min(threshold, expectation * 88 / 100);
    return threshold;
}

long long negotiatedWageDemand(const Career& career,
                               const Team& buyer,
                               const Team& seller,
                               const Player& player,
                               NegotiationProfile profile,
                               NegotiationPromise promise,
                               bool competingClubPresent) {
    long long wage = max(player.wage, static_cast<long long>(wageDemandFor(player) *
                                                             negotiationWageFactor(profile) *
                                                             promiseWageFactor(promise)));
    
    // Apply manager stress: stressed managers accept higher wages
    double stressModifier = getStressNegotiationModifier(career.managerStress);
    wage = static_cast<long long>(wage * stressModifier);
    
    const ClubAppealFactors factors = buildClubAppealFactors(career, buyer);
    const int projectAdjustment = projectAppealAdjustment(factors, buyer, player);
    wage = wage * (100 + agentDifficulty(player) / 14) / 100;
    if (competingClubPresent) wage = wage * 106 / 100;
    if (teamPrestigeScore(buyer) + 4 < teamPrestigeScore(seller)) wage = wage * 103 / 100;
    if (promise == NegotiationPromise::Starter) wage = wage * 102 / 100;
    if (promise == NegotiationPromise::Prospect && player.age <= 21) wage = wage * 97 / 100;
    if (buyer.debt > buyer.sponsorWeekly * 18) wage = wage * 102 / 100;
    if (factors.score > clubAppealScore(career, seller) + 10) wage = wage * 97 / 100;
    if (projectAdjustment >= 8) wage = wage * 96 / 100;
    else if (projectAdjustment <= -6) wage = wage * 105 / 100;
    return max(player.wage, wage);
}

long long signingBonusDemand(const Player& player, long long referenceFee, bool preContract) {
    long long basis = preContract ? wageDemandFor(player) * 4 : estimatedAgentFee(player, referenceFee);
    return max(preContract ? 20000LL : 12000LL, basis / (preContract ? 1 : 2));
}

bool negotiatePlayerSide(const Career& career,
                         const Team& buyer,
                         const Team& seller,
                         const Player& player,
                         NegotiationProfile profile,
                         NegotiationPromise promise,
                         bool competingClubPresent,
                         bool preContract,
                         long long referenceFee,
                         NegotiationState& state) {
    string rejectionReason;
    if (playerRejectsMove(career, buyer, seller, player, promise, rejectionReason)) {
        state.status = rejectionReason;
        pushRound(state, rejectionReason);
        return false;
    }

    const long long demandedWage =
        negotiatedWageDemand(career, buyer, seller, player, profile, promise, competingClubPresent);
    const long long demandedBonus = signingBonusDemand(player, referenceFee, preContract);
    const long long demandedAgentFee = estimatedAgentFee(player, max(referenceFee, player.value / 2 + 1));
    const long long demandedLoyaltyBonus = max(preContract ? 18000LL : 12000LL, demandedWage * (preContract ? 5 : 3));
    const long long demandedAppearanceBonus = max(500LL, demandedWage / 26);
    const int demandedWeeks = promiseContractWeeks(promise, max(preContract ? 104 : player.contractWeeks, 78));
    const long long demandedClause =
        max(static_cast<long long>(player.value * negotiationClauseFactor(profile)),
            max(demandedWage * 42, (referenceFee + demandedBonus + demandedAgentFee) * 2));

    state.playerDemand = demandedWage;
    state.agreedPromisedRole = promiseLabel(promise);

    long long openingWage = max(player.wage, demandedWage * (profile == NegotiationProfile::Safe ? 98 : 91) / 100);
    if (profile == NegotiationProfile::Aggressive) openingWage = max(player.wage, demandedWage * 84 / 100);
    pushRound(state,
              "Propuesta salarial " + formatMoneyValue(openingWage) +
                  " | demanda del agente " + formatMoneyValue(demandedWage) +
                  " | fee agente " + formatMoneyValue(demandedAgentFee) +
                  (competingClubPresent ? " | hay competencia" : ""));

    long long improvedWage = moveTowards(openingWage,
                                         demandedWage,
                                         profile == NegotiationProfile::Safe ? 0.82
                                         : profile == NegotiationProfile::Balanced ? 0.66
                                                                                  : 0.52);
    pushRound(state, "El club mejora salario a " + formatMoneyValue(improvedWage) +
                         " y ofrece rol " + promiseLabel(promise) + ".");

    long long finalWage = moveTowards(improvedWage,
                                      demandedWage,
                                      profile == NegotiationProfile::Safe ? 0.90
                                      : profile == NegotiationProfile::Balanced ? 0.80
                                                                               : 0.68);
    long long acceptanceFloor = demandedWage * (promise == NegotiationPromise::Starter ? 95 : 97) / 100;
    if (promise == NegotiationPromise::Prospect && player.age <= 21) {
        acceptanceFloor = demandedWage * 93 / 100;
    }

    if (finalWage < acceptanceFloor) {
        state.status = "El entorno de " + player.name + " considera insuficiente la propuesta contractual.";
        pushRound(state, state.status);
        return false;
    }

    state.playerAccepted = true;
    state.agreedWage = finalWage;
    state.agreedBonus = demandedBonus;
    state.agreedAgentFee = demandedAgentFee;
    state.agreedLoyaltyBonus = demandedLoyaltyBonus;
    state.agreedAppearanceBonus = demandedAppearanceBonus;
    state.agreedClause = demandedClause;
    state.agreedContractWeeks = demandedWeeks;
    pushRound(state,
              "Acuerdo con el jugador: salario " + formatMoneyValue(state.agreedWage) +
                  ", firma " + formatMoneyValue(state.agreedBonus) +
                  ", agente " + formatMoneyValue(state.agreedAgentFee) +
                  ", fidelidad " + formatMoneyValue(state.agreedLoyaltyBonus) +
                  ", bonus por partido " + formatMoneyValue(state.agreedAppearanceBonus) +
                  ", clausula " + formatMoneyValue(state.agreedClause) + ".");
    return true;
}

}  // namespace

ClubTransferNegotiationResponse evaluateClubTransferNegotiationOffer(
    const Career& career,
    const Team& buyer,
    const Team& seller,
    const Player& player,
    const ClubTransferNegotiationSession& session,
    const TransferOffer& offer) {

    ClubTransferNegotiationResponse response;

    // Una negociacion cerrada o desactualizada no
    // puede aceptar nuevas ofertas.
    if (session.completed ||
        session.withdrawn ||
        session.accepted ||
        session.buyerClubName != buyer.name ||
        session.sellerClubName != seller.name ||
        session.playerName != player.name ||
        session.startSeason != career.currentSeason ||
        session.startWeek != career.currentWeek ||
        session.maxRounds <= 0 ||
        session.round < 0 ||
        session.round >= session.maxRounds ||
        buyer.name == seller.name ||
        player.onLoan) {

        response.message =
            "La negociacion no esta disponible.";
        return response;
    }

    // Primera etapa: solamente importe del traspaso.
    if (offer.transferFee <= 0 ||
        offer.transferFee > buyer.budget ||
        offer.signingBonus != 0 ||
        offer.sellOnPercentage != 0 ||
        offer.appearanceBonus != 0 ||
        offer.loan ||
        offer.loanWeeks != 0 ||
        offer.triggerReleaseClause ||
        session.sellerDemand.transferFee <= 0) {

        response.message =
            "La oferta contiene importes o "
            "condiciones no validos.";

        return response;
    }

    const long long demand =
        session.sellerDemand.transferFee;

    // Reutilizar el umbral economico del motor.
    const long long minimumFee = max(
        1LL,
        transferThreshold(demand, player)
    );

    const long double ratio =
        static_cast<long double>(offer.transferFee) /
        static_cast<long double>(demand);

    response.agreementScore = clampInt(
        static_cast<int>(
            min(100.0L, ratio * 100.0L)
        ),
        0,
        100
    );

    if (offer.transferFee >= minimumFee) {
        response.decision =
            ClubTransferNegotiationDecision::Accepted;

        response.message =
            seller.name +
            " acepta la oferta de traspaso por " +
            formatMoneyValue(offer.transferFee) + ".";

        return response;
    }

    // Si esta es la ultima ronda disponible,
    // el vendedor da por terminada la negociacion.
    if (session.round + 1 >= session.maxRounds) {
        response.decision =
            ClubTransferNegotiationDecision::Rejected;

        response.message =
            seller.name +
            " rechaza la ultima oferta de traspaso.";

        return response;
    }

    // Contraoferta entre la propuesta actual
    // y la expectativa original del vendedor.
    response.decision =
        ClubTransferNegotiationDecision::CounterOffer;

    response.counterOffer = offer;

    const long long remainingDifference =
        max(0LL, demand - offer.transferFee);

    response.counterOffer.transferFee = max(
        minimumFee,
        offer.transferFee + remainingDifference / 2
    );

    response.message =
        seller.name +
        " presenta una contraoferta por " +
        formatMoneyValue(
            response.counterOffer.transferFee
        ) + ".";

    return response;
}

PlayerTransferNegotiationResponse evaluatePlayerTransferNegotiationOffer(
    const Career& career,
    const Team& buyer,
    const Team& seller,
    const Player& player,
    const PlayerTransferNegotiationSession& session,
    const ContractOffer& offer,
    NegotiationPromise promise) {

    PlayerTransferNegotiationResponse response;

    response.counterOffer = session.requestedTerms;

    // Comprobar que la negociacion sigue vigente.
    if (session.completed ||
        session.accepted ||
        session.withdrawn ||
        session.transferCompleted ||
        session.buyerClubName != buyer.name ||
        session.sellerClubName != seller.name ||
        session.playerName != player.name ||
        session.startSeason != career.currentSeason ||
        session.startWeek != career.currentWeek ||
        session.agreedTransferFee <= 0 ||
        session.maxRounds <= 0 ||
        session.round < 0 ||
        session.round >= session.maxRounds ||
        buyer.name.empty() ||
        seller.name.empty() ||
        buyer.name == seller.name ||
        player.onLoan ||
        session.requestedTerms.promisedRole !=
            promiseLabel(promise)) {

        response.message =
            "La negociacion contractual no esta disponible.";

        return response;
    }

    // No aceptar condiciones economicas invalidas.
    if (offer.wage <= 0 ||
        offer.contractWeeks < 26 ||
        offer.contractWeeks > 260 ||
        offer.signingBonus < 0 ||
        offer.agentFee < 0 ||
        offer.loyaltyBonus < 0 ||
        offer.appearanceBonus < 0 ||
        offer.releaseClause <= 0) {

        response.message =
            "La oferta contiene condiciones contractuales invalidas.";

        return response;
    }

    const ContractOffer& requested =
        session.requestedTerms;

    // Cada componente aporta una parte de la puntuacion.
    const auto scorePart = [](
        long long offered,
        long long expected,
        int weight) {

        if (expected <= 0) {
            return weight;
        }

        const long double ratio = std::min(
            1.0L,
            static_cast<long double>(
                std::max(0LL, offered)
            ) /
            static_cast<long double>(expected)
        );

        return static_cast<int>(
            ratio * weight
        );
    };

    int score = 0;

    score += scorePart(
        offer.wage, requested.wage, 50
    );

    score += scorePart(
        offer.contractWeeks,
        requested.contractWeeks,
        14
    );

    score += scorePart(
        offer.signingBonus,
        requested.signingBonus,
        8
    );

    score += scorePart(
        offer.loyaltyBonus,
        requested.loyaltyBonus,
        6
    );

    score += scorePart(
        offer.agentFee,
        requested.agentFee,
        5
    );

    score += scorePart(
        offer.appearanceBonus,
        requested.appearanceBonus,
        4
    );

    // Una clausula menor favorece al jugador.
    if (offer.releaseClause <=
        requested.releaseClause) {

        score += 5;

    } else {
        score += scorePart(
            requested.releaseClause,
            offer.releaseClause,
            5
        );
    }

    const bool suitableRole =
        offer.promisedRole ==
            requested.promisedRole &&
        offer.promisedRole ==
            promiseLabel(promise);

    if (suitableRole) {
        score += 8;
    }

    response.agreementScore =
        std::max(0, std::min(100, score));

    const bool acceptableWage =
        static_cast<long double>(offer.wage) >=
        static_cast<long double>(
            requested.wage
        ) * 0.94L;

    // Aceptacion del representante.
    if (response.agreementScore >= 91 &&
        acceptableWage &&
        suitableRole) {

        response.decision =
            PlayerTransferNegotiationDecision::Accepted;

        response.counterOffer = offer;

        response.message =
            "El representante acepta las condiciones. "
            "El contrato queda pendiente de formalizacion.";

        return response;
    }

    // Rechazo por puntuacion demasiado baja
    // o por agotar la ultima ronda.
    const bool lastRound =
        session.round + 1 >= session.maxRounds;

    if (response.agreementScore < 38 ||
        lastRound) {

        response.decision =
            PlayerTransferNegotiationDecision::Rejected;

        response.message = lastRound
            ? "Se agotaron las rondas sin acuerdo contractual."
            : "El representante considera insuficiente "
              "la oferta presentada.";

        return response;
    }

    // El representante plantea una contraoferta.
    response.decision =
        PlayerTransferNegotiationDecision::CounterOffer;

    response.counterOffer = requested;

    response.counterOffer.wage = std::max(
        offer.wage,
        requested.wage - requested.wage / 33
    );

    response.message =
        "El representante presenta nuevas "
        "condiciones contractuales.";

    return response;
}

PlayerTransferNegotiationResponse submitPlayerTransferNegotiationOffer(
    const Career& career,
    const Team& buyer,
    const Team& seller,
    const Player& player,
    PlayerTransferNegotiationSession& session,
    const ContractOffer& offer,
    NegotiationPromise promise) {

    const PlayerTransferNegotiationResponse response =
        evaluatePlayerTransferNegotiationOffer(
            career,
            buyer,
            seller,
            player,
            session,
            offer,
            promise
        );

    // Una sesion cerrada, caducada o de otro objetivo
    // no debe consumir rondas.
    if (session.completed ||
        session.accepted ||
        session.withdrawn ||
        session.transferCompleted ||
        session.buyerClubName != buyer.name ||
        session.sellerClubName != seller.name ||
        session.playerName != player.name ||
        session.startSeason != career.currentSeason ||
        session.startWeek != career.currentWeek ||
        session.agreedTransferFee <= 0 ||
        session.maxRounds <= 0 ||
        session.round < 0 ||
        session.round >= session.maxRounds ||
        buyer.name.empty() ||
        seller.name.empty() ||
        buyer.name == seller.name ||
        player.onLoan ||
        session.requestedTerms.promisedRole !=
            promiseLabel(promise)) {

        return response;
    }

    // No consumir rondas ante importes invalidos.
    if (offer.wage <= 0 ||
        offer.contractWeeks < 26 ||
        offer.contractWeeks > 260 ||
        offer.signingBonus < 0 ||
        offer.agentFee < 0 ||
        offer.loyaltyBonus < 0 ||
        offer.appearanceBonus < 0 ||
        offer.releaseClause <= 0) {

        return response;
    }

    session.lastOffer = offer;
    ++session.round;

    if (response.decision ==
        PlayerTransferNegotiationDecision::Accepted) {

        session.agreedTerms = offer;
        session.accepted = true;
        session.completed = true;
        session.rejectionReason.clear();

    } else if (response.decision ==
               PlayerTransferNegotiationDecision::Rejected) {

        session.accepted = false;
        session.completed = true;
        session.rejectionReason = response.message;
    }

    // Una contraoferta mantiene abierta la sesion.
    // No se modifica ningun presupuesto ni plantilla.
    return response;
}

void withdrawPlayerTransferNegotiation(
    PlayerTransferNegotiationSession& session) {

    if (session.completed) {
        return;
    }

    session.accepted = false;
    session.withdrawn = true;
    session.completed = true;

    session.rejectionReason =
        "La negociacion contractual fue cancelada.";
}

PlayerTransferNegotiationSession beginPlayerTransferNegotiation(
    const Career& career,
    const Team& buyer,
    const Team& seller,
    const Player& player,
    const ClubTransferNegotiationSession& clubSession,
    NegotiationProfile profile,
    NegotiationPromise promise) {

    PlayerTransferNegotiationSession session;

    session.buyerClubName = buyer.name;
    session.sellerClubName = seller.name;
    session.playerName = player.name;
    session.startSeason = career.currentSeason;
    session.startWeek = career.currentWeek;

    // Primero debe existir un acuerdo valido
    // con el club propietario del jugador.
    if (!clubSession.completed ||
        !clubSession.accepted ||
        clubSession.withdrawn ||
        clubSession.buyerClubName != buyer.name ||
        clubSession.sellerClubName != seller.name ||
        clubSession.playerName != player.name ||
        clubSession.startSeason != career.currentSeason ||
        clubSession.startWeek != career.currentWeek ||
        clubSession.round <= 0 ||
        clubSession.round > clubSession.maxRounds ||
        clubSession.maxRounds <= 0 ||
        clubSession.agreedTerms.transferFee <= 0 ||
        clubSession.agreedTerms.transferFee !=
            clubSession.lastOffer.transferFee ||
        buyer.name.empty() ||
        seller.name.empty() ||
        buyer.name == seller.name ||
        player.name.empty() ||
        player.onLoan) {

        session.completed = true;
        session.rejectionReason =
            "No existe un acuerdo de traspaso valido.";
        return session;
    }

    // Conservar las reglas actuales de rechazo
    // cuando un jugador no desea cambiar de club.
    std::string rejectionReason;

    if (playerRejectsMove(
            career,
            buyer,
            seller,
            player,
            promise,
            rejectionReason)) {

        session.completed = true;
        session.rejectionReason = rejectionReason;
        return session;
    }

    const long long fee =
        clubSession.agreedTerms.transferFee;

    session.agreedTransferFee = fee;

    const bool competingClubPresent =
        competitionPressureScore(
            career, buyer, seller, player
        ) >= 16;

    ContractOffer& requested =
        session.requestedTerms;

    requested.wage = max(
        1LL,
        negotiatedWageDemand(
            career,
            buyer,
            seller,
            player,
            profile,
            promise,
            competingClubPresent
        )
    );

    requested.signingBonus =
        signingBonusDemand(player, fee, false);

    requested.agentFee = estimatedAgentFee(
        player,
        max(fee, player.value / 2 + 1)
    );

    requested.loyaltyBonus = max(
        12000LL,
        requested.wage * 3
    );

    requested.appearanceBonus = max(
        500LL,
        requested.wage / 26
    );

    requested.contractWeeks = min(
        260,
        max(
            26,
            promiseContractWeeks(
                promise,
                max(player.contractWeeks, 78)
            )
        )
    );

    requested.releaseClause = max(
        static_cast<long long>(
            player.value *
            negotiationClauseFactor(profile)
        ),
        max(
            requested.wage * 42,
            (fee +
             requested.signingBonus +
             requested.agentFee) * 2
        )
    );

    requested.releaseClause = max(
        1LL,
        requested.releaseClause
    );

    requested.promisedRole =
        promiseLabel(promise);

    session.round = 0;
    session.maxRounds = 4;
    session.completed = false;
    session.accepted = false;
    session.withdrawn = false;

    return session;
}

ClubTransferNegotiationResponse submitClubTransferNegotiationOffer(
    const Career& career,
    const Team& buyer,
    const Team& seller,
    const Player& player,
    ClubTransferNegotiationSession& session,
    const TransferOffer& offer) {

    const ClubTransferNegotiationResponse response =
        evaluateClubTransferNegotiationOffer(
            career,
            buyer,
            seller,
            player,
            session,
            offer
        );

    // No consumir rondas si la sesion esta cerrada,
    // corresponde a otro objetivo o ha caducado.
    if (session.completed ||
        session.withdrawn ||
        session.accepted ||
        session.buyerClubName != buyer.name ||
        session.sellerClubName != seller.name ||
        session.playerName != player.name ||
        session.startSeason != career.currentSeason ||
        session.startWeek != career.currentWeek ||
        session.maxRounds <= 0 ||
        session.round < 0 ||
        session.round >= session.maxRounds ||
        buyer.name == seller.name ||
        player.onLoan) {
        return response;
    }

    // Las ofertas invalidas tampoco consumen rondas.
    if (offer.transferFee <= 0 ||
        offer.transferFee > buyer.budget ||
        offer.signingBonus != 0 ||
        offer.sellOnPercentage != 0 ||
        offer.appearanceBonus != 0 ||
        offer.loan ||
        offer.loanWeeks != 0 ||
        offer.triggerReleaseClause ||
        session.sellerDemand.transferFee <= 0) {
        return response;
    }

    session.lastOffer = offer;
    ++session.round;

    if (response.decision ==
        ClubTransferNegotiationDecision::Accepted) {

        session.agreedTerms = offer;
        session.accepted = true;
        session.completed = true;

    } else if (
        response.decision ==
        ClubTransferNegotiationDecision::Rejected) {

        session.accepted = false;
        session.completed = true;
    }

    // Una contraoferta deja la sesion abierta.
    // El usuario decidira que proponer despues.
    return response;
}

void withdrawClubTransferNegotiation(
    ClubTransferNegotiationSession& session) {

    if (session.completed) {
        return;
    }

    session.accepted = false;
    session.withdrawn = true;
    session.completed = true;
}

ClubTransferNegotiationSession beginClubTransferNegotiation(
    const Career& career,
    const Team& buyer,
    const Team& seller,
    const Player& player) {

    ClubTransferNegotiationSession session;

    session.buyerClubName = buyer.name;
    session.sellerClubName = seller.name;
    session.playerName = player.name;

    session.startSeason = career.currentSeason;
    session.startWeek = career.currentWeek;
    session.maxRounds = 4;

    // No iniciar una negociacion con datos invalidos.
    if (buyer.name.empty() ||
        seller.name.empty() ||
        buyer.name == seller.name ||
        player.name.empty() ||
        player.onLoan) {
        session.completed = true;
        return session;
    }

    // Mantener las reglas economicas existentes.
    const bool competingClubPresent =
        competitionPressureScore(
            career, buyer, seller, player
        ) >= 16;

    session.sellerDemand.transferFee = max(
        1LL,
        transferExpectation(
            buyer,
            seller,
            player,
            competingClubPresent,
            career.managerStress
        )
    );

    // No se ha presentado ninguna oferta.
    session.round = 0;
    session.completed = false;
    session.accepted = false;
    session.withdrawn = false;

    return session;
}

NegotiationState runTransferNegotiation(const Career& career,
                                        const Team& buyer,
                                        const Team& seller,
                                        const Player& player,
                                        NegotiationProfile profile,
                                        NegotiationPromise promise) {
    NegotiationState state;
    state.competingClubPresent = competitionPressureScore(career, buyer, seller, player) >= 16;
    state.sellerExpectation = transferExpectation(buyer, seller, player, state.competingClubPresent, career.managerStress);

    long long openingFee = state.sellerExpectation * (profile == NegotiationProfile::Safe ? 97 : 90) / 100;
    if (profile == NegotiationProfile::Aggressive) openingFee = state.sellerExpectation * 83 / 100;
    pushRound(state,
              "Oferta inicial al club: " + formatMoneyValue(openingFee) +
                  " | expectativa vendedora " + formatMoneyValue(state.sellerExpectation) +
                  (state.competingClubPresent ? " | otro club sigue la operacion" : ""));

    long long sellerCounter = moveTowards(openingFee, state.sellerExpectation, 0.72);
    state.latestCounter = sellerCounter;
    pushRound(state, seller.name + " responde con " + formatMoneyValue(sellerCounter) + ".");

    long long improvedFee = moveTowards(openingFee,
                                        state.sellerExpectation,
                                        profile == NegotiationProfile::Safe ? 0.78
                                        : profile == NegotiationProfile::Balanced ? 0.64
                                                                                  : 0.48);
    pushRound(state, buyer.name + " mejora la oferta a " + formatMoneyValue(improvedFee) + ".");

    long long finalFee = moveTowards(improvedFee,
                                     state.sellerExpectation,
                                     profile == NegotiationProfile::Safe ? 0.92
                                     : profile == NegotiationProfile::Balanced ? 0.82
                                                                              : 0.68);
    if (state.competingClubPresent) finalFee += max(10000LL, state.sellerExpectation / 28);
    state.latestCounter = finalFee;

    if (finalFee < transferThreshold(state.sellerExpectation, player)) {
        state.status = seller.name + " mantiene una contraoferta fuera de mercado para " + player.name + ".";
        pushRound(state, state.status);
        return state;
    }

    state.clubAccepted = true;
    state.agreedFee = finalFee;
    pushRound(state, "Acuerdo con " + seller.name + " por " + formatMoneyValue(state.agreedFee) + ".");

    if (!negotiatePlayerSide(career,
                             buyer,
                             seller,
                             player,
                             profile,
                             promise,
                             state.competingClubPresent,
                             false,
                             state.agreedFee,
                             state)) {
        return state;
    }

    state.status = "Acuerdo total";
    return state;
}

NegotiationState runReleaseClauseNegotiation(const Career& career,
                                             const Team& buyer,
                                             const Team& seller,
                                             const Player& player,
                                             NegotiationProfile profile,
                                             NegotiationPromise promise) {
    NegotiationState state;
    state.clubAccepted = true;
    state.agreedFee = player.releaseClause;
    state.sellerExpectation = player.releaseClause;
    state.latestCounter = player.releaseClause;
    pushRound(state, "Se ejecuta clausula de " + formatMoneyValue(player.releaseClause) + " ante " + seller.name + ".");

    state.competingClubPresent = competitionPressureScore(career, buyer, seller, player) >= 18;
    if (!negotiatePlayerSide(career,
                             buyer,
                             seller,
                             player,
                             profile,
                             promise,
                             state.competingClubPresent,
                             false,
                             state.agreedFee,
                             state)) {
        return state;
    }

    state.status = "Clausula y contrato acordados";
    return state;
}

NegotiationState runPreContractNegotiation(const Career& career,
                                           const Team& buyer,
                                           const Team& seller,
                                           const Player& player,
                                           NegotiationProfile profile,
                                           NegotiationPromise promise) {
    NegotiationState state;
    state.clubAccepted = true;
    state.agreedFee = 0;
    state.sellerExpectation = 0;
    state.latestCounter = 0;
    pushRound(state, "El club actual no recibe fee, pero el agente exige un paquete de entrada competitivo.");

    state.competingClubPresent = competitionPressureScore(career, buyer, seller, player) >= 12;
    if (!negotiatePlayerSide(career,
                             buyer,
                             seller,
                             player,
                             profile,
                             promise,
                             state.competingClubPresent,
                             true,
                             0,
                             state)) {
        return state;
    }

    state.status = "Precontrato acordado";
    return state;
}

RenewalNegotiationSession beginRenewalNegotiation(
    const Team& team,
    const Player& player,
    NegotiationPromise promise,
    int currentWeek) {

    RenewalNegotiationSession session;

    session.playerName = player.name;
    session.clubName = team.name;

    const long long baseWage = max(
        1LL,
        max(
            player.wage,
            static_cast<long long>(
                wageDemandFor(player) * promiseWageFactor(promise))
        )
    );

    const int agentMarkup = agentDifficulty(player) / 16;
    const int departureMarkup = player.wantsToLeave ? 15 : 0;
    const int promiseMarkup =
        promiseAtRisk(player, currentWeek) ? 8 : 0;

    const int totalMarkup =
        100 + agentMarkup + departureMarkup + promiseMarkup;

    ContractOffer& requested = session.requestedTerms;

    requested.wage = max(
        1LL,
        baseWage * totalMarkup / 100
    );

    requested.contractWeeks = min(
        260,
        max(
            52,
            promiseContractWeeks(
                promise,
                max(104, player.contractWeeks + 26)
            )
        )
    );

    requested.signingBonus = max(
        10000LL,
        requested.wage * 3
    );

    requested.agentFee = max(
        8000LL,
        estimatedAgentFee(
            player,
            max(1LL, player.value / 2)
        ) / 2
    );

    requested.loyaltyBonus = max(
        12000LL,
        requested.wage * 3
    );

    requested.appearanceBonus = max(
        500LL,
        requested.wage / 28
    );

    requested.releaseClause = max(
        player.value * 2,
        requested.wage * 40
    );

    requested.promisedRole = promiseLabel(promise);

    session.lastOffer = requested;

    return session;
}
RenewalNegotiationResponse evaluateRenewalNegotiationOffer(
    const Team& team,
    const Player& player,
    const RenewalNegotiationSession& session,
    const ContractOffer& offer,
    NegotiationPromise promise,
    int currentWeek) {

    RenewalNegotiationResponse response;
    response.counterOffer = session.requestedTerms;

    if (session.completed || session.withdrawn) {
        response.message = "La negociacion ya esta cerrada.";
        return response;
    }

    if (session.playerName != player.name ||
        session.clubName != team.name ||
        session.maxRounds <= 0 ||
        session.round < 0 ||
        session.round >= session.maxRounds) {
        response.message = "La sesion de negociacion no es valida.";
        return response;
    }

    if (offer.wage <= 0 ||
        offer.contractWeeks < 26 ||
        offer.contractWeeks > 260 ||
        offer.signingBonus < 0 ||
        offer.agentFee < 0 ||
        offer.loyaltyBonus < 0 ||
        offer.appearanceBonus < 0 ||
        offer.releaseClause <= 0) {

        response.message =
            "La oferta contiene condiciones contractuales invalidas.";
        return response;
    }

    const ContractOffer& requested = session.requestedTerms;

    auto scorePart = [](long long offered,
                        long long expected,
                        int weight) {
        if (expected <= 0) return weight;

        const double proportion = std::min(
            1.0,
            static_cast<double>(std::max(0LL, offered)) /
                static_cast<double>(expected)
        );

        return static_cast<int>(proportion * weight);
    };

    int score = 0;

    score += scorePart(offer.wage, requested.wage, 50);
    score += scorePart(
        offer.contractWeeks, requested.contractWeeks, 14);
    score += scorePart(
        offer.signingBonus, requested.signingBonus, 8);
    score += scorePart(
        offer.loyaltyBonus, requested.loyaltyBonus, 6);
    score += scorePart(
        offer.agentFee, requested.agentFee, 5);
    score += scorePart(
        offer.appearanceBonus, requested.appearanceBonus, 4);

    if (offer.releaseClause <= requested.releaseClause) {
        score += 5;
    } else {
        score += scorePart(
            requested.releaseClause,
            offer.releaseClause,
            5
        );
    }

    const bool suitableRole =
        offer.promisedRole == requested.promisedRole &&
        !renewalNeedsStrongerPromise(
            player, promise, currentWeek);

    if (suitableRole) {
        score += 8;
    }

    response.agreementScore = std::min(100, std::max(0, score));

    const bool acceptableWage =
        static_cast<double>(offer.wage) >=
        static_cast<double>(requested.wage) * 0.94;

    if (response.agreementScore >= 91 &&
        acceptableWage &&
        suitableRole) {

        response.decision =
            RenewalNegotiationDecision::Accepted;

        response.counterOffer = offer;

        response.message =
            "El representante acepta las condiciones. "
            "El contrato esta listo para su firma.";

        return response;
    }

    const bool lastRound =
        session.round + 1 >= session.maxRounds;

    if (response.agreementScore < 38 || lastRound) {
        response.decision =
            RenewalNegotiationDecision::Rejected;

        response.message = lastRound
            ? "Se agotaron las rondas de negociacion sin acuerdo."
            : "El representante considera la oferta demasiado baja.";

        return response;
    }

    response.decision =
        RenewalNegotiationDecision::CounterOffer;

    ContractOffer counter = requested;

    // Una contraoferta del agente debe ser aceptable si
    // el club decide asumir sus condiciones completas.
    counter.wage = std::max(
        offer.wage,
        requested.wage - requested.wage / 20
    );

    counter.contractWeeks = std::max(
        offer.contractWeeks,
        requested.contractWeeks
    );

    counter.signingBonus = std::max(
        offer.signingBonus,
        requested.signingBonus
    );

    counter.agentFee = std::max(
        offer.agentFee,
        requested.agentFee
    );

    counter.loyaltyBonus = std::max(
        offer.loyaltyBonus,
        requested.loyaltyBonus
    );

    counter.appearanceBonus = std::max(
        offer.appearanceBonus,
        requested.appearanceBonus
    );

    counter.releaseClause = std::min(
        offer.releaseClause,
        requested.releaseClause
    );

    counter.promisedRole = requested.promisedRole;

    response.counterOffer = counter;

    response.message =
        "El representante presenta una contraoferta. "
        "Puedes mejorar las condiciones o retirarte.";

    if (!suitableRole) {
        response.message =
            "El jugador exige una promesa de rol mas adecuada. "
            "El representante presenta nuevas condiciones.";
    }

    return response;
}

RenewalNegotiationResponse submitRenewalNegotiationOffer(
    const Team& team,
    const Player& player,
    RenewalNegotiationSession& session,
    const ContractOffer& offer,
    NegotiationPromise promise,
    int currentWeek) {

    const RenewalNegotiationResponse response =
        evaluateRenewalNegotiationOffer(
            team, player, session, offer,
            promise, currentWeek
        );

    // Una sesion cerrada o invalida no debe cambiar.
    if (session.completed ||
        session.withdrawn ||
        session.playerName != player.name ||
        session.clubName != team.name ||
        session.maxRounds <= 0 ||
        session.round < 0 ||
        session.round >= session.maxRounds) {
        return response;
    }

    // Las ofertas invalidas no consumen una ronda.
    if (offer.wage <= 0 ||
        offer.contractWeeks < 26 ||
        offer.contractWeeks > 260 ||
        offer.signingBonus < 0 ||
        offer.agentFee < 0 ||
        offer.loyaltyBonus < 0 ||
        offer.appearanceBonus < 0 ||
        offer.releaseClause <= 0) {
        return response;
    }

    session.lastOffer = offer;
    ++session.round;

    if (response.decision ==
        RenewalNegotiationDecision::Accepted) {
        session.accepted = true;
        session.completed = true;
    } else if (response.decision ==
               RenewalNegotiationDecision::Rejected) {
        session.accepted = false;
        session.completed = true;
    }

    return response;
}

void withdrawRenewalNegotiation(
    RenewalNegotiationSession& session) {

    if (session.completed) return;

    session.accepted = false;
    session.withdrawn = true;
    session.completed = true;
}

NegotiationState runRenewalNegotiation(const Career& career,
                                       const Team& team,
                                       const Player& player,
                                       NegotiationProfile profile,
                                       NegotiationPromise promise,
                                       int currentWeek) {
    (void)career;
    (void)team;
    NegotiationState state;
    if (renewalNeedsStrongerPromise(player, promise, currentWeek)) {
        state.status = player.name + " exige una promesa contractual acorde a su rol actual.";
        pushRound(state, state.status);
        return state;
    }

    state.clubAccepted = true;
    state.sellerExpectation = 0;
    state.competingClubPresent = false;
    const long long demandedWage = max(player.wage,
                                       static_cast<long long>(wageDemandFor(player) *
                                                              negotiationWageFactor(profile) *
                                                              promiseWageFactor(promise)));
    state.playerDemand = demandedWage * (100 + agentDifficulty(player) / 16) / 100;
    long long openingWage = max(player.wage, state.playerDemand * (profile == NegotiationProfile::Safe ? 97 : 90) / 100);
    if (profile == NegotiationProfile::Aggressive) openingWage = max(player.wage, state.playerDemand * 84 / 100);
    pushRound(state, "Renovacion: oferta inicial " + formatMoneyValue(openingWage) +
                         " | demanda " + formatMoneyValue(state.playerDemand) + ".");

    long long improvedWage = moveTowards(openingWage,
                                         state.playerDemand,
                                         profile == NegotiationProfile::Safe ? 0.78
                                         : profile == NegotiationProfile::Balanced ? 0.62
                                                                                  : 0.48);
    pushRound(state, "El agente estira la cuerda y el club responde con " + formatMoneyValue(improvedWage) + ".");

    long long finalWage = moveTowards(improvedWage,
                                      state.playerDemand,
                                      profile == NegotiationProfile::Safe ? 0.88
                                      : profile == NegotiationProfile::Balanced ? 0.78
                                                                               : 0.66);
    long long acceptanceFloor = state.playerDemand * (promise == NegotiationPromise::Starter ? 95 : 97) / 100;
    if (player.wantsToLeave) acceptanceFloor = state.playerDemand;
    if (finalWage < acceptanceFloor) {
        state.status = player.name + " no acepta renovar en esos terminos.";
        pushRound(state, state.status);
        return state;
    }

    state.playerAccepted = true;
    state.agreedWage = finalWage;
    state.agreedBonus = max(10000LL, finalWage * 3);
    state.agreedAgentFee = max(8000LL, estimatedAgentFee(player, player.value / 2 + 1) / 2);
    state.agreedLoyaltyBonus = max(12000LL, finalWage * 3);
    state.agreedAppearanceBonus = max(500LL, finalWage / 28);
    state.agreedClause = max(static_cast<long long>(player.value * negotiationClauseFactor(profile)),
                             finalWage * (profile == NegotiationProfile::Safe ? 48 : 40));
    state.agreedContractWeeks =
        promiseContractWeeks(promise, max(profile == NegotiationProfile::Aggressive ? 78 : 104, player.contractWeeks + 52));
    state.agreedPromisedRole = promiseLabel(promise);
    pushRound(state,
              "Renovacion cerrada: salario " + formatMoneyValue(state.agreedWage) +
                  ", firma " + formatMoneyValue(state.agreedBonus) +
                  ", agente " + formatMoneyValue(state.agreedAgentFee) +
                  ", fidelidad " + formatMoneyValue(state.agreedLoyaltyBonus) +
                  ", bonus por partido " + formatMoneyValue(state.agreedAppearanceBonus) +
                  ", contrato " + to_string(state.agreedContractWeeks) + " semanas.");
    state.status = "Renovacion acordada";
    return state;
}
