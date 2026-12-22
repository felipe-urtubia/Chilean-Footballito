#pragma once

#include "career/app_services.h"
#include "engine/models.h"
#include "transfers/transfer_types.h"

#include <string>
#include <vector>

double negotiationFeeFactor(NegotiationProfile profile);
double negotiationWageFactor(NegotiationProfile profile);
double negotiationClauseFactor(NegotiationProfile profile);
std::string negotiationLabel(NegotiationProfile profile);

std::string promiseLabel(NegotiationPromise promise);
double promiseWageFactor(NegotiationPromise promise);
int promiseContractWeeks(NegotiationPromise promise, int currentWeeks);
int desiredStartsForPromise(NegotiationPromise promise, const Player& player);
int promisedRoleProgress(const Player& player);
int promisedRoleTarget(const Player& player, int currentWeek);
int promisedRoleMinutesProgress(const Player& player);
int promisedRoleMinutesTarget(const Player& player, int currentWeek);
int promisedRoleFulfillmentPercent(const Player& player, int currentWeek);
std::string promisedRoleStatus(const Player& player, int currentWeek);

std::string personalityLabel(const Player& player);
std::vector<const Player*> dressingRoomLeaders(const Team& team);
std::string dressingRoomClimate(const Team& team);

bool promiseAtRisk(const Player& player, int currentWeek);
int promisesAtRisk(const Team& team, int currentWeek);
void applyNegotiatedPromise(Player& player, NegotiationPromise promise);

long long estimatedAgentFee(const Player& player, long long transferFee);
long long wageDemandFor(const Player& player);
int agentDifficulty(const Player& player);
int squadCompetitionAtRole(const Team& team, const Player& target);
long long rivalrySurcharge(const Team& buyer, const Team& seller, long long baseFee);
int clubAppealScore(const Career& career, const Team& team);
ClubAppealFactors buildClubAppealFactors(const Career& career, const Team& team);
bool playerRejectsMove(const ClubAppealFactors& factors,
                       const Team& buyer,
                       const Team& seller,
                       const Player& player,
                       NegotiationPromise promise,
                       std::string& reason);
bool playerRejectsMove(const Career& career,
                       const Team& buyer,
                       const Team& seller,
                       const Player& player,
                       NegotiationPromise promise,
                       std::string& reason);
bool renewalNeedsStrongerPromise(const Player& player, NegotiationPromise promise, int currentWeek);

ClubTransferNegotiationResponse evaluateClubTransferNegotiationOffer(
    const Career& career,
    const Team& buyer,
    const Team& seller,
    const Player& player,
    const ClubTransferNegotiationSession& session,
    const TransferOffer& offer);

PlayerTransferNegotiationResponse evaluatePlayerTransferNegotiationOffer(
    const Career& career,
    const Team& buyer,
    const Team& seller,
    const Player& player,
    const PlayerTransferNegotiationSession& session,
    const ContractOffer& offer,
    NegotiationPromise promise);

PlayerTransferNegotiationResponse submitPlayerTransferNegotiationOffer(
    const Career& career,
    const Team& buyer,
    const Team& seller,
    const Player& player,
    PlayerTransferNegotiationSession& session,
    const ContractOffer& offer,
    NegotiationPromise promise);

void withdrawPlayerTransferNegotiation(
    PlayerTransferNegotiationSession& session);

PlayerTransferNegotiationSession beginPlayerTransferNegotiation(
    const Career& career,
    const Team& buyer,
    const Team& seller,
    const Player& player,
    const ClubTransferNegotiationSession& clubSession,
    NegotiationProfile profile,
    NegotiationPromise promise);

ClubTransferNegotiationResponse submitClubTransferNegotiationOffer(
    const Career& career,
    const Team& buyer,
    const Team& seller,
    const Player& player,
    ClubTransferNegotiationSession& session,
    const TransferOffer& offer);

void withdrawClubTransferNegotiation(
    ClubTransferNegotiationSession& session);

ClubTransferNegotiationSession beginClubTransferNegotiation(
    const Career& career,
    const Team& buyer,
    const Team& seller,
    const Player& player);

NegotiationState runTransferNegotiation(const Career& career,
                                        const Team& buyer,
                                        const Team& seller,
                                        const Player& player,
                                        NegotiationProfile profile,
                                        NegotiationPromise promise);
NegotiationState runReleaseClauseNegotiation(const Career& career,
                                             const Team& buyer,
                                             const Team& seller,
                                             const Player& player,
                                             NegotiationProfile profile,
                                             NegotiationPromise promise);
NegotiationState runPreContractNegotiation(const Career& career,
                                           const Team& buyer,
                                           const Team& seller,
                                           const Player& player,
                                           NegotiationProfile profile,
                                           NegotiationPromise promise);
RenewalNegotiationSession beginRenewalNegotiation(
    const Team& team,
    const Player& player,
    NegotiationPromise promise,
    int currentWeek);

RenewalNegotiationResponse evaluateRenewalNegotiationOffer(
    const Team& team,
    const Player& player,
    const RenewalNegotiationSession& session,
    const ContractOffer& offer,
    NegotiationPromise promise,
    int currentWeek);
RenewalNegotiationResponse submitRenewalNegotiationOffer(
    const Team& team,
    const Player& player,
    RenewalNegotiationSession& session,
    const ContractOffer& offer,
    NegotiationPromise promise,
    int currentWeek);

void withdrawRenewalNegotiation(
    RenewalNegotiationSession& session);

NegotiationState runRenewalNegotiation(const Career& career,
                                       const Team& team,
                                       const Player& player,
                                       NegotiationProfile profile,
                                       NegotiationPromise promise,
                                       int currentWeek);
