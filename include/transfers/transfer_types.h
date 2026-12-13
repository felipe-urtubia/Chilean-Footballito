#pragma once

#include "engine/team_personality.h"

#include <string>
#include <vector>

struct TransferTarget {
    std::string clubName;
    std::string playerName;
    std::string position;
    int qualityScore = 0;
    int potentialScore = 0;
    long long expectedFee = 0;
    long long expectedWage = 0;
    int age = 0;
    bool availableForLoan = false;
    bool contractRunningOut = false;
    int squadNeedScore = 0;
    int fitScore = 0;
    int affordabilityScore = 0;
    int scoutingConfidence = 0;
    int competitionScore = 0;
    int readinessScore = 0;
    int medicalRisk = 0;
    int upsideScore = 0;
    long long expectedAgentFee = 0;
    bool onShortlist = false;
    bool urgentNeed = false;
    std::string scoutingNote;
    double totalScore = 0.0;
};

struct TransferOffer {
    long long transferFee = 0;
    long long signingBonus = 0;
    long long sellOnPercentage = 0;
    long long appearanceBonus = 0;
    bool loan = false;
    int loanWeeks = 0;
    bool triggerReleaseClause = false;
};

enum class ClubTransferNegotiationDecision {
    Accepted,
    CounterOffer,
    Rejected
};

struct ClubTransferNegotiationSession {
    std::string buyerClubName;
    std::string sellerClubName;
    std::string playerName;

    int startSeason = 0;
    int startWeek = 0;

    TransferOffer sellerDemand;
    TransferOffer lastOffer;
    TransferOffer agreedTerms;

    int round = 0;
    int maxRounds = 4;

    bool completed = false;
    bool accepted = false;
    bool withdrawn = false;
};

struct ClubTransferNegotiationResponse {
    ClubTransferNegotiationDecision decision =
        ClubTransferNegotiationDecision::Rejected;

    TransferOffer counterOffer;
    int agreementScore = 0;
    std::string message;
};
struct ContractOffer {
    long long wage = 0;
    long long signingBonus = 0;
    long long agentFee = 0;
    long long loyaltyBonus = 0;
    long long releaseClause = 0;
    long long appearanceBonus = 0;
    int contractWeeks = 0;
    std::string promisedRole;
};

struct NegotiationState {
    int round = 0;
    bool clubAccepted = false;
    bool playerAccepted = false;
    bool competingClubPresent = false;
    std::string status;
    long long sellerExpectation = 0;
    long long playerDemand = 0;
    long long latestCounter = 0;
    long long agreedFee = 0;
    long long agreedWage = 0;
    long long agreedBonus = 0;
    long long agreedAgentFee = 0;
    long long agreedLoyaltyBonus = 0;
    long long agreedClause = 0;
    long long agreedAppearanceBonus = 0;
    int agreedContractWeeks = 0;
    std::string agreedPromisedRole;
    std::vector<std::string> roundSummaries;
};

enum class RenewalNegotiationDecision {
    Accepted,
    CounterOffer,
    Rejected
};

struct PlayerTransferNegotiationSession {
    std::string buyerClubName;
    std::string sellerClubName;
    std::string playerName;

    int startSeason = 0;
    int startWeek = 0;

    long long agreedTransferFee = 0;

    ContractOffer requestedTerms;
    ContractOffer lastOffer;
    ContractOffer agreedTerms;

    int round = 0;
    int maxRounds = 4;

    bool completed = false;
    bool accepted = false;
    bool withdrawn = false;
    bool transferCompleted = false;

    std::string rejectionReason;
};

enum class PlayerTransferNegotiationDecision {
    Accepted,
    CounterOffer,
    Rejected
};

struct PlayerTransferNegotiationResponse {
    PlayerTransferNegotiationDecision decision =
        PlayerTransferNegotiationDecision::Rejected;

    ContractOffer counterOffer;
    int agreementScore = 0;
    std::string message;
};

struct RenewalNegotiationSession {
    std::string playerName;
    std::string clubName;
    ContractOffer requestedTerms;
    ContractOffer lastOffer;
    int round = 0;
    int maxRounds = 4;
    bool completed = false;
    bool accepted = false;
    bool contractSigned = false;
    bool withdrawn = false;
};

struct RenewalNegotiationResponse {
    RenewalNegotiationDecision decision =
        RenewalNegotiationDecision::Rejected;
    ContractOffer counterOffer;
    int agreementScore = 0;
    std::string message;
};
struct ClubAppealFactors {
    int score = 0;
    std::string climate;
    int promiseRiskCount = 0;
};

struct ClubTransferStrategy {
    std::string weakestPosition;
    std::string surplusPosition;
    bool needsLiquidity = false;
    bool youthFocus = false;
    bool promotionPush = false;
    bool needsStarter = false;
    bool trustYouthCover = false;
    int rotationRisk = 0;
    int salePressure = 0;
    int maxTargets = 0;
    long long maxTransferBudget = 0;
    long long maxWageBudget = 0;
    int averageStarterSkill = 0;
    int prestigeScore = 0;
    std::vector<std::string> priorityPositions;
    std::vector<std::string> thinPositions;
    std::vector<std::string> youthCoverPositions;
    std::vector<std::string> saleCandidates;
    TeamPersonalityProfile profile;
    ClubAppealFactors appeal;
};
