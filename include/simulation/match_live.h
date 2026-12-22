#pragma once
#include "simulation/match_engine.h"
#include "simulation/match_context.h"
#include "simulation/match_phase.h"
#include <algorithm>
#include <cmath>

namespace match_live {

inline int allowance(const MatchTimeline& timeline, int end) {
    int seconds = 30;
    for (const auto& e : timeline.events) {
        if (e.minute <= end - 45 || e.minute > end || e.addedMinute) continue;
        if (e.type == MatchEventType::Goal) seconds += 40;
        if (e.type == MatchEventType::Substitution) seconds += 25;
        if (e.type == MatchEventType::Injury) seconds += 75;
        if (e.type == MatchEventType::RedCard) seconds += 40;
    }
    return std::clamp((seconds+30)/60,1,8);
}

inline bool interruptsPlay(MatchEventType type) {
    switch (type) {
        case MatchEventType::Goal: case MatchEventType::Miss:
        case MatchEventType::Foul: case MatchEventType::Corner:
        case MatchEventType::Offside: case MatchEventType::Injury:
        case MatchEventType::RedCard: case MatchEventType::YellowCard:
        case MatchEventType::Substitution: return true;
        default: return false;
    }
}

inline void changeWeather(MatchContext& context, int roll) {
    if (context.weather == "Despejado") {
        context.weather = roll < 40 ? "Viento" : roll < 75 ? "Lluvia" : "Calor";
    } else if (context.weather == "Lluvia" && roll < 65) {
        context.weather = "Viento";
    } else if (context.weather == "Viento" && roll < 45) {
        context.weather = "Lluvia";
    } else {
        context.weather = "Despejado";
    }
    context.weatherModifier = context.weather == "Viento" ? .97 : context.weather == "Calor" ? .92
        : context.weather == "Lluvia" ? .95 : 1.;
}

inline void conditions(const MatchContext& context, TeamMatchSnapshot& team) {
    if (context.weather == "Lluvia") team.pressResistance -= 4;
    if (context.weather == "Viento") team.lineBreakThreat -= 5;
    if (context.weather == "Calor") team.fatigueFactor *= .96;
}

inline void applyTalk(match_engine::TeamTalk choice, int halfTimeLead, TeamMatchSnapshot& team) {
    using match_engine::TeamTalk;
    switch (choice) {
        case TeamTalk::Encourage:
            team.moraleFactor *= halfTimeLead < 0 ? 1.06 : 1.025;
            break;
        case TeamTalk::Praise:
            team.defensiveShape += halfTimeLead > 0 ? 6 : 2;
            team.pressResistance += 3;
            break;
        case TeamTalk::Demand:
            team.attackPower += 5;
            team.defensePower -= 3;
            break;
        default: break;
    }
}

// Cada lado usa el mismo sorteo para sus cadenas, progresiones, ataques y
// ocasiones. Así una ocasión conserva la jugada previa y su tasa por 15 min.
inline void sampleMinute(MatchPhaseEvaluation& phase, double home, double away) {
    auto sample = [](int count, double roll) { return int(roll * 15.0 < count); };
    auto& report = phase.report;
    report.homePossessionChains = phase.homePossessionChains = sample(phase.homePossessionChains,home);
    report.awayPossessionChains = phase.awayPossessionChains = sample(phase.awayPossessionChains,away);
    report.homeProgressions = phase.homeProgressions = sample(phase.homeProgressions,home);
    report.awayProgressions = phase.awayProgressions = sample(phase.awayProgressions,away);
    report.homeAttacks = phase.homeAttacks = sample(phase.homeAttacks,home);
    report.awayAttacks = phase.awayAttacks = sample(phase.awayAttacks,away);
    phase.homeChanceCount = sample(phase.homeChanceCount,home);
    phase.awayChanceCount = sample(phase.awayChanceCount,away);
}

// Conservar seis tramos en el informe y sumar el descuento al tramo respectivo.
inline void summarize(MatchTimeline& timeline, const std::string& home, const std::string& away) {
    std::vector<MatchPhaseReport> reports;
    size_t cursor = 0;
    for (int end=15; end<=90; end+=15) {
        const auto first = cursor;
        while (cursor < timeline.phases.size() && timeline.phases[cursor].minuteEnd <= end) ++cursor;
        if (first == cursor) continue;
        auto r = timeline.phases[first];
        int share = r.homePossessionShare;
        for (size_t i=first+1; i<cursor; ++i) {
            const auto& p = timeline.phases[i];
            share += p.homePossessionShare;
            r.homePossessionChains += p.homePossessionChains;
            r.awayPossessionChains += p.awayPossessionChains;
            r.homeProgressions += p.homeProgressions;
            r.awayProgressions += p.awayProgressions;
            r.homeAttacks += p.homeAttacks;
            r.awayAttacks += p.awayAttacks;
            r.homeShotsGenerated += p.homeShotsGenerated;
            r.awayShotsGenerated += p.awayShotsGenerated;
            r.homeTacticalChange |= p.homeTacticalChange;
            r.awayTacticalChange |= p.awayTacticalChange;
            r.homePlayersAvailable = p.homePlayersAvailable;
            r.awayPlayersAvailable = p.awayPlayersAvailable;
            r.intensity += p.intensity;
            r.injuryRisk += p.injuryRisk;
            r.homeDefensiveRisk += p.homeDefensiveRisk;
            r.awayDefensiveRisk += p.awayDefensiveRisk;
            r.homeChanceProbability += p.homeChanceProbability;
            r.awayChanceProbability += p.awayChanceProbability;
            r.homeUrgency += p.homeUrgency;
            r.awayUrgency += p.awayUrgency;
        }
        double n = double(cursor-first);
        r.minuteEnd = end;
        r.homePossessionShare = int(std::round(share/n));
        r.awayPossessionShare = 100-r.homePossessionShare;
        r.dominantTeam = r.homePossessionShare >= 50 ? home : away;
        r.intensity /= n;
        r.injuryRisk /= n;
        r.homeDefensiveRisk /= n;
        r.awayDefensiveRisk /= n;
        r.homeChanceProbability /= n;
        r.awayChanceProbability /= n;
        r.homeUrgency /= n;
        r.awayUrgency /= n;
        reports.push_back(r);
    }
    timeline.phases = std::move(reports);
}
} // namespace match_live
