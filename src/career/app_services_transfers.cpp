#include "career/app_services.h"

#include "career/career_reports.h"
#include "career/team_management.h"
#include "competition/competition.h"
#include "engine/debt_system.h"
#include "engine/models.h"
#include "transfers/negotiation_system.h"
#include "transfers/transfer_market.h"
#include "utils/utils.h"

#include <algorithm>
#include <limits>

using namespace std;

namespace {

ServiceResult failure(const string& message) {
    ServiceResult result;
    result.ok = false;
    result.messages.push_back(message);
    return result;
}

string incomingPlayerRestriction(const Career& career, const Team& seller, const string& playerName) {
    if (transfer_market::hasPendingPreContract(career, seller.name, playerName)) {
        return "El jugador ya tiene un precontrato pendiente.";
    }
    if (team_mgmt::playerIndexByName(*career.myTeam, playerName) >= 0) {
        return "El jugador ya existe en la plantilla compradora.";
    }
    return "";
}

string debtRestrictionMessage(const Career& career, long long transferCost, long long playerWage) {
    if (!career.myTeam) return "No hay una carrera activa.";
    if (!career.debtStatus.canBuyPlayers) {
        return "La deuda bloquea fichajes: la directiva exige control financiero antes de comprar.";
    }
    if (!canAffordTransfer(career.debtStatus, transferCost, playerWage)) {
        return "La deuda restringe esta operacion: costo y salario superan el margen permitido.";
    }
    if (!career.debtStatus.canOfferHighSalaries &&
        playerWage > max(12000LL, career.myTeam->sponsorWeekly / 2)) {
        return "La deuda activa un techo salarial: no puedes ofrecer ese salario semanal.";
    }
    return "";
}

long long totalNegotiationCommitment(const NegotiationState& state) {
    return state.agreedFee + state.agreedBonus + state.agreedAgentFee + state.agreedLoyaltyBonus;
}

string describeContractExtras(const NegotiationState& state) {
    return string("firma ") + formatMoneyValue(state.agreedBonus) +
           " | agente " + formatMoneyValue(state.agreedAgentFee) +
           " | fidelidad " + formatMoneyValue(state.agreedLoyaltyBonus) +
           " | bonus por partido " + formatMoneyValue(state.agreedAppearanceBonus);
}

void applyContractPerformanceClauses(Player& player, const ContractOffer& offer) {
    const long long appearance = max(0LL, offer.appearanceBonus);
    const string position = normalizePosition(player.position);
    player.contractAppearanceBonus = appearance;
    player.contractGoalBonus = appearance * (position == "DEL" ? 3LL : position == "MED" ? 2LL : 1LL);
    player.contractCleanSheetBonus =
        (position == "ARQ" || position == "DEF") ? appearance * 2LL : 0LL;
    player.contractPromotionBonus = offer.wage > numeric_limits<long long>::max() / 4
        ? numeric_limits<long long>::max() : max(0LL, offer.wage * 4LL);
    player.contractTitleBonus = offer.wage > numeric_limits<long long>::max() / 6
        ? numeric_limits<long long>::max() : max(0LL, offer.wage * 6LL);
    // Las estadísticas anteriores a la firma no generan pagos retroactivos.
    player.contractBonusAppearancesPaid = player.matchesPlayed;
    player.contractBonusGoalsPaid = player.goals;
    player.contractBonusCleanSheetsPaid = player.cleanSheets;
    player.contractBonusSeasonPaid = -1;
}

void eraseNamedSelection(vector<string>& values, const string& name) {
    values.erase(remove(values.begin(), values.end(), name), values.end());
}

ServiceResult failureFromNegotiation(const NegotiationState& state, const string& fallback) {
    ServiceResult result;
    result.ok = false;
    result.messages.push_back(state.status.empty() ? fallback : state.status);
    result.messages.insert(result.messages.end(), state.roundSummaries.begin(), state.roundSummaries.end());
    return result;
}

ServiceResult transferWindowClosedFailure(const Career& career, const string& operation) {
    ServiceResult result;
    result.ok = false;
    result.messages.push_back("Mercado cerrado: no puedes cerrar " + operation + " en la semana " +
                              to_string(career.currentWeek) + ".");
    result.messages.push_back(transfer_market::transferWindowLabel(career));
    result.messages.push_back("Puedes avanzar scouting, renovar contratos o firmar precontratos elegibles.");
    return result;
}

void appendNegotiationMessages(ServiceResult& result, const NegotiationState& state) {
    result.messages.insert(result.messages.end(), state.roundSummaries.begin(), state.roundSummaries.end());
}

void registerNegotiatedPromise(Career& career, const Player& player, NegotiationPromise promise) {
    if (!career.myTeam || promise == NegotiationPromise::None) return;
    const int seasonDeadline = max(career.currentWeek, static_cast<int>(career.schedule.size()));
    career.activePromises.push_back({
        player.name,
        "Minutos",
        promiseLabel(promise),
        career.currentWeek,
        min(seasonDeadline, career.currentWeek + 8),
        promisedRoleMinutesProgress(player),
        false,
        false,
    });
}

}  // namespace

ServiceResult finalizeInteractiveTransferService(
    Career& career,
    ClubTransferNegotiationSession& clubSession,
    PlayerTransferNegotiationSession& playerSession,
    NegotiationProfile profile,
    NegotiationPromise promise) {

    if (!career.myTeam) {
        return failure("No hay una carrera activa.");
    }

    if (playerSession.transferCompleted) {
        return failure("Este fichaje ya fue formalizado.");
    }

    if (!transfer_market::isTransferWindowOpen(career)) {
        return transferWindowClosedFailure(
            career, "fichajes interactivos");
    }

    // Ambos acuerdos deben estar aceptados y cerrados.
    if (!clubSession.completed ||
        !clubSession.accepted ||
        clubSession.withdrawn ||
        !playerSession.completed ||
        !playerSession.accepted ||
        playerSession.withdrawn ||
        clubSession.maxRounds <= 0 ||
        playerSession.maxRounds <= 0 ||
        clubSession.round <= 0 ||
        playerSession.round <= 0 ||
        clubSession.round > clubSession.maxRounds ||
        playerSession.round > playerSession.maxRounds) {

        return failure(
            "No existen dos acuerdos de negociacion validos.");
    }

    Team& buyer = *career.myTeam;

    // Comprobar identidad y vigencia de ambos acuerdos.
    if (buyer.name != clubSession.buyerClubName ||
        buyer.name != playerSession.buyerClubName ||
        clubSession.sellerClubName !=
            playerSession.sellerClubName ||
        clubSession.playerName !=
            playerSession.playerName ||
        clubSession.startSeason != career.currentSeason ||
        playerSession.startSeason != career.currentSeason ||
        clubSession.startWeek != career.currentWeek ||
        playerSession.startWeek != career.currentWeek) {

        return failure(
            "Los acuerdos no corresponden a esta operacion.");
    }

    Team* seller = career.findTeamByName(
        clubSession.sellerClubName);

    if (!seller || seller == &buyer) {
        return failure(
            "No se encontro el club vendedor.");
    }

    const int sellerIndex = team_mgmt::playerIndexByName(
        *seller, clubSession.playerName);

    if (sellerIndex < 0) {
        return failure(
            "El jugador ya no pertenece al club vendedor.");
    }

    const string playerRestriction = incomingPlayerRestriction(career, *seller, clubSession.playerName);
    if (!playerRestriction.empty()) return failure(playerRestriction);

    const int maximumSquad = getCompetitionConfig(
        buyer.division).maxSquadSize;

    if (maximumSquad > 0 &&
        static_cast<int>(buyer.players.size()) >=
            maximumSquad) {

        return failure(
            "La plantilla ya alcanzo el limite permitido.");
    }

    if (seller->players.size() <= 18) {
        return failure(
            "El vendedor no puede liberar mas jugadores.");
    }

    const Player& sourcePlayer =
        seller->players[static_cast<size_t>(sellerIndex)];

    if (sourcePlayer.onLoan) {
        return failure(
            "El jugador esta cedido y no esta disponible.");
    }

    // Comprobar que el precio solicitado sigue vigente.
    const ClubTransferNegotiationSession currentClubTerms =
        beginClubTransferNegotiation(
            career, buyer, *seller, sourcePlayer);

    if (currentClubTerms.completed ||
        currentClubTerms.sellerDemand.transferFee <= 0 ||
        currentClubTerms.sellerDemand.transferFee !=
            clubSession.sellerDemand.transferFee) {

        return failure(
            "Las condiciones del club vendedor han cambiado.");
    }

    const long long fee =
        clubSession.agreedTerms.transferFee;

    if (fee <= 0 ||
        fee != clubSession.lastOffer.transferFee ||
        fee != playerSession.agreedTransferFee) {

        return failure(
            "El importe del traspaso no coincide "
            "con los acuerdos aceptados.");
    }

    // Verificar nuevamente la aceptacion del vendedor.
    ClubTransferNegotiationSession clubVerification =
        clubSession;

    clubVerification.completed = false;
    clubVerification.accepted = false;
    clubVerification.round = clubSession.round - 1;

    const ClubTransferNegotiationResponse clubCheck =
        evaluateClubTransferNegotiationOffer(
            career,
            buyer,
            *seller,
            sourcePlayer,
            clubVerification,
            clubSession.agreedTerms
        );

    if (clubCheck.decision !=
        ClubTransferNegotiationDecision::Accepted) {

        return failure(
            "El acuerdo con el vendedor ya no es valido.");
    }

    // Recalcular las exigencias contractuales actuales.
    const PlayerTransferNegotiationSession currentPlayerTerms =
        beginPlayerTransferNegotiation(
            career,
            buyer,
            *seller,
            sourcePlayer,
            clubSession,
            profile,
            promise
        );

    if (currentPlayerTerms.completed) {
        return failure(
            "El jugador ya no acepta negociar el fichaje.");
    }

    const auto sameContract = [](
        const ContractOffer& a,
        const ContractOffer& b) {

        return a.wage == b.wage &&
               a.signingBonus == b.signingBonus &&
               a.agentFee == b.agentFee &&
               a.loyaltyBonus == b.loyaltyBonus &&
               a.releaseClause == b.releaseClause &&
               a.appearanceBonus == b.appearanceBonus &&
               a.contractWeeks == b.contractWeeks &&
               a.promisedRole == b.promisedRole;
    };

    if (!sameContract(
            playerSession.requestedTerms,
            currentPlayerTerms.requestedTerms) ||
        !sameContract(
            playerSession.agreedTerms,
            playerSession.lastOffer)) {

        return failure(
            "Las condiciones contractuales "
            "no coinciden con la negociacion.");
    }

    const ContractOffer& contract =
        playerSession.agreedTerms;

    if (contract.promisedRole != promiseLabel(promise)) {
        return failure(
            "El rol prometido no coincide con el acuerdo.");
    }

    // Volver a evaluar la oferta contractual aceptada.
    PlayerTransferNegotiationSession playerVerification =
        playerSession;

    playerVerification.completed = false;
    playerVerification.accepted = false;
    playerVerification.round = playerSession.round - 1;

    const PlayerTransferNegotiationResponse playerCheck =
        evaluatePlayerTransferNegotiationOffer(
            career,
            buyer,
            *seller,
            sourcePlayer,
            playerVerification,
            contract,
            promise
        );

    if (playerCheck.decision !=
        PlayerTransferNegotiationDecision::Accepted) {

        return failure(
            "El acuerdo contractual ya no es aceptable.");
    }

    // Validar los importes antes de calcular los pagos.
    if (contract.wage <= 0 ||
        contract.contractWeeks < 26 ||
        contract.contractWeeks > 260 ||
        contract.releaseClause <= 0 ||
        contract.signingBonus < 0 ||
        contract.agentFee < 0 ||
        contract.loyaltyBonus < 0 ||
        contract.appearanceBonus < 0) {

        return failure(
            "El contrato contiene condiciones invalidas.");
    }

    const long long limit =
        numeric_limits<long long>::max();

    long long totalCost = fee;

    const long long additionalCosts[] = {
        contract.signingBonus,
        contract.agentFee,
        contract.loyaltyBonus
    };

    // Evitar desbordamientos del coste total.
    for (const long long cost : additionalCosts) {
        if (cost > limit - totalCost) {
            return failure(
                "El coste total del fichaje es demasiado alto.");
        }

        totalCost += cost;
    }

    if (contract.wage > limit / 6) {
        return failure(
            "El salario solicitado es demasiado alto.");
    }

    const long long salaryReserve = contract.wage * 6;

    if (salaryReserve > limit - totalCost) {
        return failure(
            "El compromiso financiero es demasiado alto.");
    }

    if (seller->budget > limit - fee) {
        return failure(
            "El presupuesto vendedor excederia el limite.");
    }

    const string restriction = debtRestrictionMessage(
        career, totalCost, contract.wage);

    if (!restriction.empty()) {
        return failure(restriction);
    }

    // La reserva salarial se comprueba, no se descuenta.
    if (buyer.budget < totalCost + salaryReserve) {
        return failure(
            "Presupuesto insuficiente para completar "
            "el fichaje y cubrir la reserva salarial.");
    }

    // Todas las validaciones terminaron correctamente.
    // A partir de aqui se formaliza la transferencia.
    Player signedPlayer = sourcePlayer;

    signedPlayer.wage = contract.wage;
    signedPlayer.contractWeeks = contract.contractWeeks;
    signedPlayer.releaseClause = contract.releaseClause;

    signedPlayer.onLoan = false;
    signedPlayer.parentClub.clear();
    signedPlayer.loanWeeksRemaining = 0;
    signedPlayer.wantsToLeave = false;

    signedPlayer.happiness = clampInt(
        signedPlayer.happiness + 4, 1, 99);

    applyNegotiatedPromise(signedPlayer, promise);
    applyContractPerformanceClauses(signedPlayer, contract);

    signedPlayer.promisedPosition =
        normalizePosition(signedPlayer.position);

    // Descontar el coste del comprador y pagar al vendedor.
    buyer.budget -= totalCost;
    seller->budget += fee;

    buyer.addPlayer(signedPlayer, career.currentSeason);

    registerNegotiatedPromise(
        career, signedPlayer, promise);

    team_mgmt::detachPlayerFromSelections(
        *seller, signedPlayer.name);

    eraseNamedSelection(
        career.scoutingShortlist,
        seller->name + "|" + signedPlayer.name
    );

    seller->players.erase(
        seller->players.begin() + sellerIndex);

    ensureTeamIdentity(buyer);
    ensureTeamIdentity(*seller);

    playerSession.transferCompleted = true;

    career.addNews(
        signedPlayer.name +
        " llega a " + buyer.name +
        " desde " + seller->name +
        " tras completar una negociacion interactiva.");

    ServiceResult result;
    result.ok = true;

    result.messages.push_back(
        "Fichaje interactivo completado: " +
        signedPlayer.name +
        " | traspaso " + formatMoneyValue(fee) +
        " | salario " + formatMoneyValue(contract.wage) +
        " | firma " + formatMoneyValue(contract.signingBonus) +
        " | agente " + formatMoneyValue(contract.agentFee) +
        " | fidelidad " + formatMoneyValue(contract.loyaltyBonus) +
        " | contrato " + to_string(contract.contractWeeks) +
        " sem | rol " + contract.promisedRole +
        " | cláusulas: partido " + formatMoneyValue(signedPlayer.contractAppearanceBonus) +
        ", gol " + formatMoneyValue(signedPlayer.contractGoalBonus) +
        ", valla " + formatMoneyValue(signedPlayer.contractCleanSheetBonus) +
        ", ascenso " + formatMoneyValue(signedPlayer.contractPromotionBonus) +
        ", título " + formatMoneyValue(signedPlayer.contractTitleBonus) + ".");

    return result;
}

ServiceResult buyTransferTargetService(Career& career,
                                       const string& sellerTeamName,
                                       const string& playerName,
                                       NegotiationProfile profile,
                                       NegotiationPromise promise) {
    if (!career.myTeam) return failure("No hay una carrera activa.");
    if (!transfer_market::isTransferWindowOpen(career)) {
        return transferWindowClosedFailure(career, "fichajes inmediatos");
    }
    Team* seller = career.findTeamByName(sellerTeamName);
    if (!seller || seller == career.myTeam) return failure("No se encontro el club vendedor.");
    int sellerIdx = team_mgmt::playerIndexByName(*seller, playerName);
    if (sellerIdx < 0) return failure("No se encontro el jugador seleccionado.");
    const string playerRestriction = incomingPlayerRestriction(career, *seller, playerName);
    if (!playerRestriction.empty()) return failure(playerRestriction);
    int maxSquadSize = getCompetitionConfig(career.myTeam->division).maxSquadSize;
    if (maxSquadSize > 0 && static_cast<int>(career.myTeam->players.size()) >= maxSquadSize) {
        return failure("Tu plantel ya alcanzo el maximo permitido para la division.");
    }
    if (seller->players.size() <= 18) return failure("El club vendedor no libera jugadores con un plantel tan corto.");
    ensureTeamIdentity(*career.myTeam);
    ensureTeamIdentity(*seller);
    Player player = seller->players[static_cast<size_t>(sellerIdx)];
    if (player.onLoan) return failure("El jugador esta a prestamo y no esta disponible.");

    NegotiationState negotiation = runTransferNegotiation(career, *career.myTeam, *seller, player, profile, promise);
    if (!negotiation.clubAccepted || !negotiation.playerAccepted) {
        return failureFromNegotiation(negotiation, "La negociacion no pudo cerrarse.");
    }
    const long long totalCost = totalNegotiationCommitment(negotiation);
    const string debtRestriction = debtRestrictionMessage(career, totalCost, negotiation.agreedWage);
    if (!debtRestriction.empty()) {
        return failureFromNegotiation(negotiation, debtRestriction);
    }
    if (career.myTeam->budget < totalCost) {
        return failureFromNegotiation(negotiation, "Presupuesto insuficiente para cerrar la operacion.");
    }

    player.wage = negotiation.agreedWage;
    player.contractWeeks = negotiation.agreedContractWeeks;
    player.releaseClause = negotiation.agreedClause;
    player.onLoan = false;
    player.parentClub.clear();
    player.loanWeeksRemaining = 0;
    player.wantsToLeave = false;
    player.happiness = clampInt(player.happiness + 4, 1, 99);
    applyNegotiatedPromise(player, promise);
    ContractOffer negotiatedContract;
    negotiatedContract.wage = negotiation.agreedWage;
    negotiatedContract.appearanceBonus = negotiation.agreedAppearanceBonus;
    applyContractPerformanceClauses(player, negotiatedContract);
    player.promisedPosition = normalizePosition(player.position);
    career.myTeam->budget -= totalCost;
    career.myTeam->addPlayer(player, career.currentSeason);
    registerNegotiatedPromise(career, player, promise);
    seller->budget += negotiation.agreedFee;
    team_mgmt::detachPlayerFromSelections(*seller, player.name);
    eraseNamedSelection(career.scoutingShortlist, seller->name + "|" + player.name);
    seller->players.erase(seller->players.begin() + sellerIdx);
    ensureTeamIdentity(*career.myTeam);
    ensureTeamIdentity(*seller);
    career.addNews(player.name + " firma con " + career.myTeam->name + " desde " + seller->name +
                   " con un paquete contractual que incluye agente y bonus de fidelidad.");
    ServiceResult result;
    result.ok = true;
    result.messages.push_back("Fichaje completado: " + player.name + " llega desde " + seller->name +
                              " por " + formatMoneyValue(negotiation.agreedFee) +
                              " | salario " + formatMoneyValue(negotiation.agreedWage) +
                              " | " + describeContractExtras(negotiation) +
                              " | contrato " + to_string(negotiation.agreedContractWeeks) +
                              " sem | promesa " + negotiation.agreedPromisedRole + ".");
    appendNegotiationMessages(result, negotiation);
    return result;
}

ServiceResult triggerReleaseClauseService(Career& career,
                                          const string& sellerTeamName,
                                          const string& playerName,
                                          NegotiationProfile profile,
                                          NegotiationPromise promise) {
    if (!career.myTeam) return failure("No hay una carrera activa.");
    if (!transfer_market::isTransferWindowOpen(career)) {
        return transferWindowClosedFailure(career, "clausulas de salida");
    }
    Team* seller = career.findTeamByName(sellerTeamName);
    if (!seller || seller == career.myTeam) return failure("No se encontro el club vendedor.");
    int sellerIdx = team_mgmt::playerIndexByName(*seller, playerName);
    if (sellerIdx < 0) return failure("No se encontro el jugador seleccionado.");
    const string playerRestriction = incomingPlayerRestriction(career, *seller, playerName);
    if (!playerRestriction.empty()) return failure(playerRestriction);
    int maxSquadSize = getCompetitionConfig(career.myTeam->division).maxSquadSize;
    if (maxSquadSize > 0 && static_cast<int>(career.myTeam->players.size()) >= maxSquadSize) {
        return failure("Tu plantel ya alcanzo el maximo permitido para la division.");
    }

    ensureTeamIdentity(*career.myTeam);
    ensureTeamIdentity(*seller);
    Player player = seller->players[static_cast<size_t>(sellerIdx)];
    if (player.onLoan) return failure("El jugador esta a prestamo y no esta disponible.");

    NegotiationState negotiation =
        runReleaseClauseNegotiation(career, *career.myTeam, *seller, player, profile, promise);
    if (!negotiation.clubAccepted || !negotiation.playerAccepted) {
        return failureFromNegotiation(negotiation, "No se pudo cerrar la clausula.");
    }
    const long long totalCost = totalNegotiationCommitment(negotiation);
    const string debtRestriction = debtRestrictionMessage(career, totalCost, negotiation.agreedWage);
    if (!debtRestriction.empty()) {
        return failureFromNegotiation(negotiation, debtRestriction);
    }
    if (career.myTeam->budget < totalCost) {
        return failureFromNegotiation(negotiation, "Presupuesto insuficiente para ejecutar la clausula.");
    }

    player.wage = negotiation.agreedWage;
    player.contractWeeks = negotiation.agreedContractWeeks;
    player.releaseClause = negotiation.agreedClause;
    player.onLoan = false;
    player.parentClub.clear();
    player.loanWeeksRemaining = 0;
    player.wantsToLeave = false;
    player.happiness = clampInt(player.happiness + 4, 1, 99);
    applyNegotiatedPromise(player, promise);
    ContractOffer negotiatedContract;
    negotiatedContract.wage = negotiation.agreedWage;
    negotiatedContract.appearanceBonus = negotiation.agreedAppearanceBonus;
    applyContractPerformanceClauses(player, negotiatedContract);
    player.promisedPosition = normalizePosition(player.position);

    career.myTeam->budget -= totalCost;
    career.myTeam->addPlayer(player, career.currentSeason);
    registerNegotiatedPromise(career, player, promise);
    seller->budget += negotiation.agreedFee;
    team_mgmt::detachPlayerFromSelections(*seller, player.name);
    eraseNamedSelection(career.scoutingShortlist, seller->name + "|" + player.name);
    seller->players.erase(seller->players.begin() + sellerIdx);
    ensureTeamIdentity(*career.myTeam);
    ensureTeamIdentity(*seller);
    career.addNews(player.name + " llega a " + career.myTeam->name +
                   " tras ejecutar su clausula con un contrato reforzado por agente y bonus de fidelidad.");

    ServiceResult result;
    result.ok = true;
    result.messages.push_back("Clausula ejecutada: " + player.name + " llega desde " + seller->name +
                              " por " + formatMoneyValue(negotiation.agreedFee) +
                              " | salario " + formatMoneyValue(negotiation.agreedWage) +
                              " | " + describeContractExtras(negotiation) +
                              " | promesa " + negotiation.agreedPromisedRole + ".");
    appendNegotiationMessages(result, negotiation);
    return result;
}

ServiceResult signPreContractService(Career& career,
                                     const string& sellerTeamName,
                                     const string& playerName,
                                     NegotiationProfile profile,
                                     NegotiationPromise promise) {
    if (!career.myTeam) return failure("No hay una carrera activa.");
    Team* seller = career.findTeamByName(sellerTeamName);
    if (!seller || seller == career.myTeam) return failure("No se encontro el club del jugador.");
    int sellerIdx = team_mgmt::playerIndexByName(*seller, playerName);
    if (sellerIdx < 0) return failure("No se encontro el jugador seleccionado.");
    const string playerRestriction = incomingPlayerRestriction(career, *seller, playerName);
    if (!playerRestriction.empty()) return failure(playerRestriction);
    const Player& player = seller->players[static_cast<size_t>(sellerIdx)];
    if (player.onLoan) return failure("No se puede firmar precontrato con un jugador cedido.");
    if (player.contractWeeks > 12) return failure("El jugador aun no es elegible para precontrato.");
    ensureTeamIdentity(*career.myTeam);
    ensureTeamIdentity(*seller);

    NegotiationState negotiation =
        runPreContractNegotiation(career, *career.myTeam, *seller, player, profile, promise);
    if (!negotiation.playerAccepted) {
        return failureFromNegotiation(negotiation, "El precontrato no pudo cerrarse.");
    }
    const long long upfrontCost = negotiation.agreedBonus + negotiation.agreedAgentFee + negotiation.agreedLoyaltyBonus;
    const string debtRestriction = debtRestrictionMessage(career, upfrontCost, negotiation.agreedWage);
    if (!debtRestriction.empty()) {
        return failureFromNegotiation(negotiation, debtRestriction);
    }
    if (career.myTeam->budget < upfrontCost) {
        return failureFromNegotiation(negotiation, "Presupuesto insuficiente para el paquete de firma.");
    }
    career.myTeam->budget -= upfrontCost;
    eraseNamedSelection(career.scoutingShortlist, seller->name + "|" + player.name);
    career.pendingTransfers.push_back({player.name,
                                       seller->name,
                                       career.myTeam->name,
                                       career.currentSeason + 1,
                                       0,
                                       upfrontCost,
                                       negotiation.agreedWage,
                                       negotiation.agreedContractWeeks,
                                       true,
                                       false,
                                       negotiation.agreedPromisedRole});
    career.addNews(player.name + " firma un precontrato con " + career.myTeam->name +
                   " tras acordar un paquete completo con agente y bonus.");
    ServiceResult result;
    result.ok = true;
    result.messages.push_back("Precontrato firmado para la temporada siguiente. " +
                              describeContractExtras(negotiation) +
                              " | salario " + formatMoneyValue(negotiation.agreedWage) +
                              " | promesa " + negotiation.agreedPromisedRole + ".");
    appendNegotiationMessages(result, negotiation);
    return result;
}

ServiceResult renewPlayerContractService(Career& career,
                                         const string& playerName,
                                         NegotiationProfile profile,
                                         NegotiationPromise promise) {
    if (!career.myTeam) return failure("No hay una carrera activa.");
    Team& team = *career.myTeam;
    int index = team_mgmt::playerIndexByName(team, playerName);
    if (index < 0) return failure("No se encontro el jugador seleccionado.");
    Player& player = team.players[static_cast<size_t>(index)];

    if (player.lastRenewedSeason == career.currentSeason) {
        return failure(
            "Este jugador ya ha renovado su contrato esta temporada. "
            "Podras negociar nuevamente en la proxima temporada."
        );
    }

    ensureTeamIdentity(team);

    NegotiationState negotiation =
        runRenewalNegotiation(career, team, player, profile, promise, career.currentWeek);
    if (!negotiation.playerAccepted) {
        return failureFromNegotiation(negotiation, "La renovacion no pudo cerrarse.");
    }
    const long long upfrontCost = negotiation.agreedBonus + negotiation.agreedAgentFee + negotiation.agreedLoyaltyBonus;
    const string debtRestriction = debtRestrictionMessage(career, upfrontCost, negotiation.agreedWage);
    if (!debtRestriction.empty()) {
        return failureFromNegotiation(negotiation, debtRestriction);
    }
    if (team.budget < negotiation.agreedWage * 6 + upfrontCost) {
        return failureFromNegotiation(negotiation, "Presupuesto insuficiente para renovar al jugador.");
    }

    team.budget -= upfrontCost;
    player.wage = negotiation.agreedWage;
    player.contractWeeks = negotiation.agreedContractWeeks;
    player.releaseClause = negotiation.agreedClause;
    player.wantsToLeave = false;
    player.happiness = clampInt(player.happiness + 6, 1, 99);
    applyNegotiatedPromise(player, promise);
    ContractOffer negotiatedContract;
    negotiatedContract.wage = negotiation.agreedWage;
    negotiatedContract.appearanceBonus = negotiation.agreedAppearanceBonus;
    applyContractPerformanceClauses(player, negotiatedContract);
    player.promisedPosition = normalizePosition(player.position);
    registerNegotiatedPromise(career, player, promise);
    ensureTeamIdentity(team);
    player.lastRenewedSeason = career.currentSeason;
    career.addNews(player.name + " renueva con " + team.name +
                   " despues de una negociacion con agente, fidelidad y bonus por partido.");
    ServiceResult result;
    result.ok = true;
    result.messages.push_back("Contrato renovado: " + player.name + " | salario " +
                              formatMoneyValue(negotiation.agreedWage) +
                              " | contrato " + to_string(negotiation.agreedContractWeeks) +
                              " sem | " + describeContractExtras(negotiation) +
                              " | promesa " + negotiation.agreedPromisedRole + ".");
    appendNegotiationMessages(result, negotiation);
    return result;
}

ServiceResult renegotiatePlayerRoleService(Career& career,
                                           const string& playerName,
                                           NegotiationPromise promise) {
    if (!career.myTeam) return failure("No hay una carrera activa.");
    Team& team = *career.myTeam;
    const int index = team_mgmt::playerIndexByName(team, playerName);
    if (index < 0) return failure("No se encontro el jugador seleccionado.");
    Player& player = team.players[static_cast<size_t>(index)];
    const string previousRole = player.promisedRole.empty() ? "Sin promesa" : player.promisedRole;
    const string nextRole = promiseLabel(promise);
    if (previousRole == nextRole) return failure("El jugador ya tiene ese rol contractual.");
    if (promise == NegotiationPromise::Starter && squadCompetitionAtRole(team, player) >= 4 &&
        player.skill + 3 < team.getAverageSkill()) {
        return failure("El jugador no acepta una promesa de titularidad con tanta competencia interna.");
    }
    applyNegotiatedPromise(player, promise);
    player.promisedPosition = normalizePosition(player.position);
    player.happiness = clampInt(player.happiness + (promise == NegotiationPromise::None ? 1 : 4), 1, 99);
    career.activePromises.erase(
        remove_if(career.activePromises.begin(), career.activePromises.end(),
                  [&](const SquadPromise& active) {
                      return active.subjectName == player.name && active.category == "Minutos";
                  }),
        career.activePromises.end());
    registerNegotiatedPromise(career, player, promise);
    career.addNews(player.name + " renegocia su rol contractual: " + previousRole + " -> " + nextRole + ".");
    ServiceResult result;
    result.ok = true;
    result.messages.push_back("Rol renegociado para " + player.name + ": " + previousRole + " -> " + nextRole + ".");
    result.messages.push_back("Cumplimiento actual: " + promisedRoleStatus(player, career.currentWeek) + ".");
    return result;
}

ServiceResult finalizeRenewalNegotiationService(
    Career& career,
    RenewalNegotiationSession& session,
    NegotiationPromise promise) {

    if (!career.myTeam) {
        return failure("No hay una carrera activa.");
    }

    if (session.contractSigned) {
        return failure("Este contrato ya fue firmado.");
    }

    if (!session.completed ||
        !session.accepted ||
        session.withdrawn ||
        session.round <= 0 ||
        session.round > session.maxRounds) {
        return failure(
            "No existe un acuerdo de renovacion aceptado."
        );
    }

    Team& team = *career.myTeam;

    if (team.name != session.clubName) {
        return failure(
            "La negociacion pertenece a otro club."
        );
    }

    const int index = team_mgmt::playerIndexByName(
        team, session.playerName
    );

    if (index < 0) {
        return failure(
            "El jugador ya no pertenece al club."
        );
    }

    Player& player = team.players[static_cast<size_t>(index)];

    if (player.lastRenewedSeason == career.currentSeason) {
        return failure(
            "Este jugador ya ha renovado su contrato esta temporada. "
            "Podras negociar nuevamente en la proxima temporada."
        );
    }

    const ContractOffer& offer = session.lastOffer;

    if (offer.promisedRole != promiseLabel(promise) ||
        offer.promisedRole !=
            session.requestedTerms.promisedRole) {
        return failure(
            "La promesa de rol no coincide con el acuerdo."
        );
    }

    // Comprobar nuevamente que la oferta sigue siendo aceptable.
    RenewalNegotiationSession verification = session;
    verification.completed = false;
    verification.accepted = false;
    verification.round = session.round - 1;

    const RenewalNegotiationResponse check =
        evaluateRenewalNegotiationOffer(
            team,
            player,
            verification,
            offer,
            promise,
            career.currentWeek
        );

    if (check.decision !=
        RenewalNegotiationDecision::Accepted) {
        return failure(
            "Las condiciones ya no permiten formalizar "
            "este acuerdo."
        );
    }

    const long long limit =
        numeric_limits<long long>::max();

    if (offer.wage <= 0 ||
        offer.contractWeeks < 26 ||
        offer.contractWeeks > 260 ||
        offer.releaseClause <= 0 ||
        offer.signingBonus < 0 ||
        offer.agentFee < 0 ||
        offer.loyaltyBonus < 0 ||
        offer.appearanceBonus < 0) {
        return failure(
            "El contrato contiene valores invalidos."
        );
    }

    // Evitar desbordamientos en los calculos del presupuesto.
    if (offer.signingBonus > limit - offer.agentFee) {
        return failure("El coste contractual es demasiado alto.");
    }

    const long long partialCost =
        offer.signingBonus + offer.agentFee;

    if (partialCost > limit - offer.loyaltyBonus) {
        return failure("El coste contractual es demasiado alto.");
    }

    const long long upfrontCost =
        partialCost + offer.loyaltyBonus;

    if (offer.wage > limit / 6) {
        return failure("El salario solicitado es demasiado alto.");
    }

    const long long salaryReserve = offer.wage * 6;

    if (upfrontCost > limit - salaryReserve) {
        return failure("El compromiso financiero es demasiado alto.");
    }

    const string restriction = debtRestrictionMessage(
        career,
        upfrontCost,
        offer.wage
    );

    if (!restriction.empty()) {
        return failure(restriction);
    }

    if (team.budget < upfrontCost + salaryReserve) {
        return failure(
            "Presupuesto insuficiente para firmar "
            "la renovacion."
        );
    }

    // Aplicar los cambios solo despues de validar el acuerdo.
    team.budget -= upfrontCost;

    player.wage = offer.wage;
    player.contractWeeks = offer.contractWeeks;
    player.releaseClause = offer.releaseClause;
    player.wantsToLeave = false;
    player.happiness = clampInt(
        player.happiness + 6, 1, 99
    );

    applyNegotiatedPromise(player, promise);
    applyContractPerformanceClauses(player, offer);

    player.promisedPosition =
        normalizePosition(player.position);

    registerNegotiatedPromise(
        career,
        player,
        promise
    );

    ensureTeamIdentity(team);

    player.lastRenewedSeason = career.currentSeason;
    session.contractSigned = true;

    career.addNews(
        player.name +
        " renueva contrato con " +
        team.name +
        " tras una negociacion interactiva."
    );

    ServiceResult result;
    result.ok = true;

    result.messages.push_back(
        "Renovacion firmada: " + player.name +
        " | Salario " + formatMoneyValue(offer.wage) +
        " | Duracion " +
        to_string(offer.contractWeeks) + " semanas."
    );

    result.messages.push_back(
        "Coste inicial: " +
        formatMoneyValue(upfrontCost) +
        " | Prima " +
        formatMoneyValue(offer.signingBonus) +
        " | Agente " +
        formatMoneyValue(offer.agentFee) +
        " | Fidelidad " +
        formatMoneyValue(offer.loyaltyBonus)
    );

    result.messages.push_back(
        "Clausula de salida: " +
        formatMoneyValue(offer.releaseClause) +
        " | Rol " + offer.promisedRole
    );

    result.messages.push_back(
        "Cláusulas de rendimiento: partido " + formatMoneyValue(player.contractAppearanceBonus) +
        " | gol " + formatMoneyValue(player.contractGoalBonus) +
        " | valla invicta " + formatMoneyValue(player.contractCleanSheetBonus) +
        " | ascenso " + formatMoneyValue(player.contractPromotionBonus) +
        " | título " + formatMoneyValue(player.contractTitleBonus)
    );

    return result;
}

ServiceResult sellPlayerService(Career& career, const string& playerName) {
    if (!career.myTeam) return failure("No hay una carrera activa.");
    if (!transfer_market::isTransferWindowOpen(career)) {
        return transferWindowClosedFailure(career, "ventas inmediatas");
    }
    Team& team = *career.myTeam;
    ensureTeamIdentity(team);
    if (team.players.size() <= 18) return failure("Debes mantener al menos 18 jugadores en plantel.");
    int index = team_mgmt::playerIndexByName(team, playerName);
    if (index < 0) return failure("No se encontro el jugador seleccionado.");
    const Player player = team.players[static_cast<size_t>(index)];
    if (player.onLoan) return failure("No puedes vender un jugador cedido.");
    if (transfer_market::hasPendingPreContract(career, team.name, player.name)) {
        return failure("El jugador ya tiene un precontrato pendiente.");
    }
    const long long transferFee = transfer_market::directSaleFee(player);
    team.budget += transferFee;
    team_mgmt::detachPlayerFromSelections(team, player.name);
    team_mgmt::applyDepartureShock(team, player);
    career.addNews(player.name + " sale de " + team.name + " por " + formatMoneyValue(transferFee) + ".");
    team.players.erase(team.players.begin() + index);
    ensureTeamIdentity(team);
    ServiceResult result;
    result.ok = true;
    result.messages.push_back("Venta completada: " + player.name + " deja el club por " + formatMoneyValue(transferFee) + ".");
    return result;
}

ServiceResult loanInPlayerService(Career& career,
                                  const string& sellerTeamName,
                                  const string& playerName,
                                  int loanWeeks) {
    if (!career.myTeam) return failure("No hay una carrera activa.");
    if (!transfer_market::isTransferWindowOpen(career)) {
        return transferWindowClosedFailure(career, "prestamos entrantes");
    }
    Team* seller = career.findTeamByName(sellerTeamName);
    if (!seller || seller == career.myTeam) return failure("No se encontro el club de origen.");
    int sellerIdx = team_mgmt::playerIndexByName(*seller, playerName);
    if (sellerIdx < 0) return failure("No se encontro el jugador seleccionado.");
    const string playerRestriction = incomingPlayerRestriction(career, *seller, playerName);
    if (!playerRestriction.empty()) return failure(playerRestriction);
    int maxSquadSize = getCompetitionConfig(career.myTeam->division).maxSquadSize;
    if (maxSquadSize > 0 && static_cast<int>(career.myTeam->players.size()) >= maxSquadSize) {
        return failure("Tu plantel ya alcanzo el maximo permitido para la division.");
    }

    Player player = seller->players[static_cast<size_t>(sellerIdx)];
    if (player.onLoan) return failure("El jugador ya esta cedido.");
    if (player.contractWeeks <= 12) return failure("El jugador no esta disponible para prestamo por su situacion contractual.");

    loanWeeks = clampInt(loanWeeks, 8, 26);
    long long fee = max(15000LL, player.value / 10);
    long long wageShare = max(player.wage / 2, wageDemandFor(player) * 55 / 100);
    const string debtRestriction = debtRestrictionMessage(career, fee, wageShare);
    if (!debtRestriction.empty()) return failure(debtRestriction);
    if (career.myTeam->budget < fee) return failure("Presupuesto insuficiente para el cargo de prestamo.");

    player.onLoan = true;
    player.parentClub = seller->name;
    player.loanWeeksRemaining = loanWeeks;
    player.wageBeforeLoan = player.wage;
    player.wage = wageShare;
    career.myTeam->budget -= fee;
    seller->budget += fee;
    team_mgmt::detachPlayerFromSelections(*seller, player.name);
    eraseNamedSelection(career.scoutingShortlist, seller->name + "|" + player.name);
    seller->players.erase(seller->players.begin() + sellerIdx);
    career.myTeam->addPlayer(player, career.currentSeason);
    career.addNews(player.name + " llega a prestamo desde " + seller->name + ".");

    ServiceResult result;
    result.ok = true;
    result.messages.push_back("Prestamo cerrado: " + player.name + " llega desde " + seller->name +
                              " | cargo " + formatMoneyValue(fee) +
                              " | salario semanal " + formatMoneyValue(wageShare) +
                              " | duracion " + to_string(loanWeeks) + " semanas.");
    return result;
}

ServiceResult loanOutPlayerService(Career& career,
                                   const string& playerName,
                                   const string& destinationTeamName,
                                   int loanWeeks) {
    if (!career.myTeam) return failure("No hay una carrera activa.");
    if (!transfer_market::isTransferWindowOpen(career)) {
        return transferWindowClosedFailure(career, "prestamos salientes");
    }
    Team* receiver = career.findTeamByName(destinationTeamName);
    if (!receiver || receiver == career.myTeam) return failure("No se encontro el club destino.");
    Team& team = *career.myTeam;
    if (team.players.size() <= 18) return failure("Necesitas mantener al menos 18 jugadores en plantel.");

    int index = team_mgmt::playerIndexByName(team, playerName);
    if (index < 0) return failure("No se encontro el jugador seleccionado.");
    const int maxSquad = getCompetitionConfig(receiver->division).maxSquadSize;
    if (maxSquad > 0 && static_cast<int>(receiver->players.size()) >= maxSquad) {
        return failure("El club destino no tiene cupo de plantel.");
    }

    Player player = team.players[static_cast<size_t>(index)];
    if (player.onLoan) return failure("No puedes ceder un jugador que ya esta prestado.");

    loanWeeks = clampInt(loanWeeks, 8, 26);
    if (transfer_market::hasPendingPreContract(career, team.name, player.name)) {
        return failure("El jugador ya tiene un precontrato pendiente.");
    }
    if (team_mgmt::playerIndexByName(*receiver, player.name) >= 0) {
        return failure("El club destino ya tiene un jugador con ese nombre.");
    }
    const long long fee = transfer_market::outgoingLoanFee(player);
    if (receiver->budget < fee) return failure("El club destino no puede pagar la cesion.");
    player.onLoan = true;
    player.parentClub = team.name;
    player.loanWeeksRemaining = loanWeeks;
    receiver->addPlayer(player, career.currentSeason);
    team.budget += fee;
    receiver->budget -= fee;
    team_mgmt::detachPlayerFromSelections(team, player.name);
    team.players.erase(team.players.begin() + index);
    career.addNews(player.name + " sale a prestamo hacia " + receiver->name + ".");

    ServiceResult result;
    result.ok = true;
    result.messages.push_back("Prestamo acordado: " + player.name + " va a " + receiver->name +
                              " | ingreso " + formatMoneyValue(fee) +
                              " | duracion " + to_string(loanWeeks) + " semanas.");
    return result;
}
