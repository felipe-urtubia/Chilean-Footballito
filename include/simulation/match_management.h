#pragma once
#include "simulation/match_context.h"
#include "simulation/match_orders.h"
#include "engine/models.h"

namespace match_management {

// Los cambios se deciden con el resultado al terminar el tramo anterior.
inline bool adaptShape(Team& team, int minute, int margin, MatchTimeline& timeline) {
    if (minute < 45 || minute >= 90) return false;
    std::string next;
    if (margin < 0 && (minute >= 60 || margin <= -2)) {
        next = minute >= 75 || margin <= -2 ? "3-4-3" : "4-3-3";
    } else if (margin > 0 && minute >= 75) {
        next = "5-3-2";
    } else if (margin == 0 && minute >= 60) {
        // Al empatar, recuperar el equilibrio solo si se había cambiado el plan.
        for (const auto& e : timeline.events)
            if (e.teamName == team.name && !e.newFormation.empty()) { next = "4-4-2"; break; }
    }
    if (next.empty() || next == team.formation) return false;
    team.formation = next;
    MatchEvent event;
    event.teamName = team.name;
    event.minute = minute;
    event.type = MatchEventType::TacticalChange;
    event.newFormation = next;
    event.description = "Cambia a " + next + (margin < 0 ? " para buscar el gol" :
                        margin > 0 ? " para proteger la ventaja" : " para equilibrar el juego");
    timeline.events.push_back(event);
    return true;
}

// Modificar la evaluación del tramo, nunca los atributos del jugador guardado.
inline void applyOrders(const std::vector<match_orders::Order>& orders, const Team& team, const Team& rival,
                        TeamMatchSnapshot& ours, TeamMatchSnapshot& theirs) {
    using namespace match_orders;
    std::vector<int> marked;
    const auto involve = [](TeamMatchSnapshot& side, size_t count, int index, int percent) {
        if (side.attackingInvolvement.empty()) side.attackingInvolvement.assign(count,100);
        side.attackingInvolvement.at(index)=percent;
    };
    for (const auto& order : orders) {
        if (!valid(order,ours.xi,theirs.xi)) continue;
        const auto& p = team.players.at(order.player);
        if (order.duty == Duty::Attack) {
            involve(ours,team.players.size(),order.player,135);
            ours.lineBreakThreat += 8;
            ours.attackPower += 2 + p.attack / 20;
            ours.defensePower -= 4;
        } else if (order.duty == Duty::Hold) {
            involve(ours,team.players.size(),order.player,40);
            ours.defensiveShape += 8;
            ours.defensePower += 2 + p.defense / 20;
            ours.attackPower -= 4;
        } else if (order.duty == Duty::Mark && !contains(marked,order.target)) {
            const auto& target = rival.players.at(order.target);
            const int effect = std::clamp((p.defense + target.attack) / 20, 2, 9);
            involve(theirs,rival.players.size(),order.target,std::clamp(65+(target.skill-p.defense)/2,45,85));
            theirs.attackPower = std::max(1,theirs.attackPower-effect);
            theirs.chanceCreation = std::max(0,theirs.chanceCreation-effect);
            ours.midfieldControl = std::max(1,ours.midfieldControl-3);
            marked.push_back(order.target);
        }
    }
}

} // namespace match_management
