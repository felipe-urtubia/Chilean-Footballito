#include "career/league_fixture_dates.h"
#include "career/season_cup.h"
#include "career/club_management.h"
#include "career/board_objective.h"
#include "gui/gui_view_builders.h"
#include "engine/player_identity.h"
#include "transfers/transfer_market.h"

#ifdef _WIN32

#include "ai/ai_squad_planner.h"
#include "career/analytics_service.h"
#include "career/inbox_service.h"
#include "career/manager_advice.h"
#include "career/medical_service.h"
#include "career/player_development.h"
#include "career/staff_service.h"
#include "career/transfer_briefing.h"
#include "ai/ai_transfer_manager.h"
#include "career/dressing_room_service.h"
#include "career/match_analysis_store.h"
#include "career/match_center_service.h"
#include "career/career_support.h"
#include "development/training_impact_system.h"
#include "finance/finance_system.h"
#include "transfers/negotiation_system.h"
#include "ui/global_search.h"
#include "utils/utils.h"

#include <algorithm>
#include <fstream>
#include <initializer_list>
#include <map>
#include <set>
#include <sstream>

namespace gui_win32 {

namespace {

const Team* selectedSetupTeam(const AppState& state) {
    if (state.gameSetup.division.empty() || state.gameSetup.club.empty()) return nullptr;
    for (const auto& team : state.career.allTeams) {
        if (team.division == state.gameSetup.division && team.name == state.gameSetup.club) return &team;
    }
    return nullptr;
}

std::string setupDivisionLabel(const AppState& state) {
    for (const auto& division : state.career.divisions) {
        if (division.id == state.gameSetup.division) return division.display;
    }
    return "Sin division";
}

std::string setupStatusLabel(const AppState& state) {
    if (state.gameSetup.ready) return "Lista para iniciar";
    if (state.gameSetup.currentStep == 1) return "Paso 1 pendiente";
    if (state.gameSetup.currentStep == 2) return "Paso 2 en progreso";
    return "Paso 3 en progreso";
}

}  // namespace

std::string pageTitleFor(GuiPage page) {
    switch (page) {
        case GuiPage::MainMenu: return game_settings::gameTitle();
        case GuiPage::Settings: return "Configuraciones";
        case GuiPage::Credits: return "Creditos";
        case GuiPage::Saves: return "Guardados";
        case GuiPage::NewCareer: return "Nueva carrera";
        case GuiPage::Dashboard: return "Resumen del club";
        case GuiPage::Squad: return "Plantilla";
        case GuiPage::Tactics: return "Tacticas";
        case GuiPage::Calendar: return "Calendario";
        case GuiPage::League: return "Liga";
        case GuiPage::Transfers: return "Fichajes";
        case GuiPage::Finances: return "Finanzas";
        case GuiPage::Youth: return "Cantera";
        case GuiPage::Board: return "Directiva";
        case GuiPage::News: return "Noticias";
    }
    return "Resumen del club";
}

std::string breadcrumbFor(GuiPage page) {
    if (page == GuiPage::MainMenu) return "Inicio > Menu principal";
    if (page == GuiPage::Settings) return "Inicio > Configuraciones";
    if (page == GuiPage::Credits) return "Inicio > Creditos";
    if (page == GuiPage::Saves) return "Inicio > Guardados";
    if (page == GuiPage::NewCareer) return "Inicio > Nueva carrera";
    return "Club > " + pageTitleFor(page);
}

bool isCongestedWeek(const Career& career) {
    return season_cup::busyWeek(career,career.myTeam);
}

std::string trainingSchedulePreview(const Team& team, bool congestedWeek, size_t limit) {
    std::ostringstream out;
    const auto schedule = development::buildWeeklyTrainingSchedule(team, congestedWeek);
    int totalLoad = 0;
    for (const auto& session : schedule) totalLoad += session.load;
    const int averageLoad = schedule.empty() ? 0 : totalLoad / static_cast<int>(schedule.size());
    out << "Carga prevista " << totalLoad << " | media " << averageLoad << "/3";
    for (size_t i = 0; i < schedule.size() && i < limit; ++i) {
        out << "\r\n" << schedule[i].day << ": " << schedule[i].focus
            << " | carga " << schedule[i].load << "/3 | " << schedule[i].note;
    }
    return out.str();
}

std::string boardStatusLabel(int confidence) {
    if (confidence >= 75) return "Muy alta";
    if (confidence >= 55) return "Estable";
    if (confidence >= 35) return "En observacion";
    if (confidence >= 20) return "Bajo presion";
    return "Critica";
}

std::vector<DashboardMetric> buildMetrics(const AppState& state, const std::vector<std::string>& alerts) {
    const Career& career = state.career;
    if (state.currentPage == GuiPage::MainMenu || state.currentPage == GuiPage::Settings ||
        state.currentPage == GuiPage::Credits || state.currentPage == GuiPage::Saves) {
        return {
            {"Titulo", game_settings::gameTitle(), kThemeAccentBlue},
            {"Volumen", game_settings::volumeLabel(state.settings.volume), kThemeAccentGreen},
            {"Dificultad", game_settings::difficultyLabel(state.settings.difficulty), kThemeAccent},
            {"Velocidad", game_settings::simulationSpeedLabel(state.settings.simulationSpeed), kThemeWarning},
            {"Simulacion", game_settings::simulationModeLabel(state.settings.simulationMode), kThemeAccentBlue}
        };
    }
    if (!career.myTeam) {
        const Team* setupTeam = selectedSetupTeam(state);
        const bool hasDivision = !state.gameSetup.division.empty();
        const bool hasClub = setupTeam != nullptr;
        const bool hasManager = !state.gameSetup.manager.empty();
        return {
            {"Division", hasDivision ? setupDivisionLabel(state) : "Pendiente", hasDivision ? kThemeAccentGreen : kThemeDanger},
            {"Club", hasClub ? setupTeam->name : "Club pendiente", hasClub ? kThemeAccentGreen : (hasDivision ? kThemeWarning : kThemeDanger)},
            {"Presupuesto", hasClub ? formatMoneyValue(setupTeam->budget) : "No disponible", hasClub ? kThemeAccentGreen : kThemeDanger},
            {"Manager", hasManager ? state.gameSetup.manager : "Pendiente", hasManager ? kThemeAccentGreen : kThemeDanger},
            {"Estado", setupStatusLabel(state), state.gameSetup.ready ? kThemeAccentGreen : kThemeWarning}
        };
    }

    return {
        {"Club", career.myTeam->name, kThemeAccentBlue},
        {"Fecha", "Temp " + std::to_string(career.currentSeason) + " / Sem " + std::to_string(career.currentWeek), kThemeAccent},
        {"Presupuesto", formatMoneyValue(career.myTeam->budget), kThemeAccentGreen},
        {"Reputacion", std::to_string(career.managerReputation), kThemeAccentBlue},
        {"Alertas", std::to_string(alerts.size()), alerts.empty() ? kThemeAccentGreen : kThemeWarning}
    };
}

LeagueTable selectedLeagueTable(const AppState& state) {
    if (state.currentFilter == "Tabla general") {
        LeagueTable table = state.career.leagueTable;
        table.sortTable();
        return table;
    }
    return buildRelevantCompetitionTable(state.career);
}

std::string findNextMatchLine(const Career& career) {
    const auto fixture = footballito_calendar::nextManagedFixture(career);
    if (!fixture.cup && !fixture.friendlyDay && season_cup::inRound(career,career.myTeam) &&
        (!fixture.opponent || season_cup::nextWeek(career)<=fixture.week))
        return season_cup::label(career)+" · "+season_cup::status(career);
    if (!fixture.opponent) return "Sin partido de liga pendiente en esta fecha.";
    return std::string(fixture.neutral ? "Neutral vs " : fixture.home ? "Local vs " : "Visita vs ") + fixture.opponent->name +
           " | " + footballito_calendar::fixtureDateLabel(career, fixture) +
           " | " + (fixture.superDay ? domestic::superName : fixture.leagueCup ? domestic::leagueName :
                    fixture.cup ? season_cup::label(career) : fixture.friendlyDay ? "Amistoso" : divisionDisplay(career.activeDivision));
}

static std::string playedFixtureDateLabel(const std::string& value) {
    footballito_calendar::Date date;
    char first, second;
    std::istringstream input(value);
    if (input >> date.day >> first >> date.month >> second >> date.year &&
        first == '/' && second == '/' && footballito_calendar::isValidDate(date)) {
        return footballito_calendar::leagueDateLabel(date);
    }
    return value;
}

std::vector<std::vector<std::string> > buildFixtureRows(const Career& career, int limit, bool currentRound) {
    std::vector<std::vector<std::string> > rows;
    const int profileIndex = career.activeHumanManagerIndex;
    const bool unemployedCareer =
        !career.myTeam &&
        profileIndex >= 0 &&
        profileIndex < static_cast<int>(career.humanManagers.size()) &&
        career.humanManagers[static_cast<size_t>(profileIndex)].teamName.empty() &&
        career.getActiveTeamCount() > 0 &&
        !career.schedule.empty();

    if (!career.myTeam && !unemployedCareer) return rows;
    int added = 0;
    const auto cups=career.myTeam ? domestic::upcoming(career,*career.myTeam) : std::vector<domestic::Match>{};
    auto appendCup=[&](const domestic::Match& m) {
        const auto* host=career.findTeamByName(m.home);
        const std::string date=m.january ? footballito_calendar::leagueDateLabel({career.cups.super.year,1,m.january})+" 19:00" :
            footballito_calendar::projectedLeagueMatchDateLabel(footballito_calendar::leagueDateAnchor(career),career.currentWeek,m.week,3)+" 20:30";
        const std::string venue=m.january?domestic::venue(career):m.neutral() || !host?"Sede neutral":club_management::stadiumName(career,*host);
        const std::string comp=m.january?"Supercopa":domestic::leagueName;
        const std::string opponent=career.myTeam->name==m.home?m.away:m.home;
        rows.push_back({date,currentRound?m.stage:comp,currentRound?m.home+" vs "+m.away:opponent,venue,currentRound?comp:m.stage});
        ++added;
    };
    if (footballito_calendar::isPreseason(career)) {
        const auto days=footballito_calendar::friendlySchedule(career);
        for (size_t i = 0; i < days.size(); ++i) {
            const int day = days[i];
            const int number = static_cast<int>(i + 1);
            for (const auto& match : footballito_calendar::friendlyRound(career, number)) {
                if (added >= limit) return rows;
                const auto* home = career.getActiveTeamAt(match.first);
                const auto* away = career.getActiveTeamAt(match.second);
                if (!home || !away || (career.myTeam && home != career.myTeam && away != career.myTeam)) continue;
                const auto* played = footballito_calendar::friendlyResult(career, number, *home, *away);
                if (!currentRound && (played || day < career.currentDate.day)) continue;
                const std::string status = played
                    ? std::to_string(played->homeGoals) + " - " + std::to_string(played->awayGoals)
                    : day == career.currentDate.day ? "Hoy" : day < career.currentDate.day ? "Sin jugar" : "Pendiente";
                rows.push_back({
                    footballito_calendar::leagueDateLabel({career.currentDate.year, 1, day}) + " " +
                        footballito_calendar::hourLabel(footballito_calendar::kickoff(career.currentSeason,-number,home->name)),
                    currentRound ? status : "Amistoso",
                    currentRound || !career.myTeam ? home->name + " vs " + away->name
                        : (home == career.myTeam ? away->name : home->name),
                    club_management::stadiumName(career,*home),
                    currentRound ? "Amistoso" : status
                });
                ++added;
            }
        }
        for (const auto& m:cups) if (m.january && added<limit) appendCup(m);
        if (currentRound) return rows;
    }
    for (int week = std::max(1, career.currentWeek); week <= static_cast<int>(career.schedule.size()) && added < limit; ++week) {
        if (currentRound && week != career.currentWeek) break;
        for (const auto& m:cups) if (m.week==week && added<limit) appendCup(m);
        if (added>=limit) break;
        if (!currentRound && week==season_cup::nextWeek(career) && season_cup::inRound(career,career.myTeam)) {
            const auto* opponent=season_cup::opponent(career,!season_cup::today(career));
            const auto date=footballito_calendar::projectedLeagueMatchDateLabel(
                footballito_calendar::leagueDateAnchor(career),career.currentWeek,week,season_cup::weekday(career));
            const bool neutral=!career.cups.national || career.cupRound>=12;
            const auto managed=footballito_calendar::nextManagedFixture(career);
            const auto* host=career.myTeam && !neutral && !managed.home ? opponent : career.myTeam;
            rows.push_back({date+" "+footballito_calendar::hourLabel(footballito_calendar::cupKickoff),
                season_cup::label(career),opponent?opponent->name:"Rival por sortear",
                neutral?"Sede neutral":host?club_management::stadiumName(career,*host):"Sede por confirmar",
                season_cup::today(career)?"Hoy":career.cups.national ? season_cup::nationalPhase(career) :
                    season_cup::stage(static_cast<int>(career.cupRemainingTeams.size()))});
            if (++added>=limit) break;
        }
        const auto& round = career.schedule[static_cast<size_t>(week - 1)];
        std::vector<size_t> order;
        for (size_t i = 0; i < round.size(); ++i) order.push_back(i);
        auto day = [&](size_t i) {
            return footballito_calendar::pendingWeekday(career,week,i);
        };
        const auto hour = [&](size_t i) {
            const auto* host = career.getActiveTeamAt(round[i].first);
            return host ? footballito_calendar::kickoff(career.currentSeason,week,host->name) : 0;
        };
        std::stable_sort(order.begin(),order.end(),[&](size_t a, size_t b) {
            return std::make_pair(day(a),hour(a)) < std::make_pair(day(b),hour(b));
        });
        for (size_t i : order) {
            const auto& match = round[i];
            const Team* home = career.getActiveTeamAt(match.first);
            const Team* away = career.getActiveTeamAt(match.second);
            if (!home || !away) continue;
            if (!currentRound && career.myTeam && home != career.myTeam && away != career.myTeam) continue;
            const auto* played = week == career.currentWeek ?
                footballito_calendar::leagueResult(career,week,*home,*away) : nullptr;
            const bool completed = played || (week == career.currentWeek && career.leagueMatchesPlayedThisWeek);
            if (completed && !currentRound) continue;
            if (added >= limit) break;
            const int weekday = footballito_calendar::pendingWeekday(career,week,i);
            const bool moved=!completed && footballito_calendar::leagueMatchDay(career,week,i,round.size(),*home,*away)>
                footballito_calendar::leagueWeekday(career.currentSeason,week,i,round.size());
            const auto date = played ? playedFixtureDateLabel(played->playedDate) : footballito_calendar::projectedLeagueMatchDateLabel(
                footballito_calendar::leagueDateAnchor(career), career.currentWeek, week, weekday);
            const std::string score = played ?
                std::to_string(played->homeGoals) + " - " + std::to_string(played->awayGoals) :
                completed ? "Jugado" : week==career.currentWeek && weekday == footballito_calendar::dayOfWeek(career.currentDate) ? "Hoy" : "Pendiente";
            rows.push_back({
                "J" + std::to_string(week) + " " + date + " " + footballito_calendar::hourLabel(hour(i)),
                currentRound ? score : divisionDisplay(career.activeDivision),
                career.myTeam && !currentRound
                    ? (home == career.myTeam ? away->name : home->name)
                    : home->name + " vs " + away->name,
                club_management::stadiumName(career,*home),
                currentRound ? divisionDisplay(career.activeDivision) : career.myTeam
                    ? (moved ? "Reprogramado" : added == 0 ? "Proximo" : "Pendiente")
                    : (week == career.currentWeek ? "Jornada actual" : "Programado")
            });
            ++added;
        }
    }
    return rows;
}

std::vector<std::string> buildAlertLines(const Career& career) {
    std::vector<std::string> alerts;
    if (!career.myTeam) {
        alerts.push_back("Crea o carga una carrera para activar alertas.");
        return alerts;
    }

    for (const auto& player : career.myTeam->players) {
        if (player.injured) {
            alerts.push_back("[Lesion] " + player.name + " - " + player.injuryType + " (" + std::to_string(player.injuryWeeks) + " sem)");
        }
        if (player.fitness < 60) {
            alerts.push_back("[Fatiga] " + player.name + " llega con condicion " + std::to_string(player.fitness));
        }
        if (player.happiness < 45) {
            alerts.push_back("[Moral] " + player.name + " baja a " + std::to_string(player.happiness));
        }
        if (player.contractWeeks <= 12) {
            alerts.push_back("[Contrato] " + player.name + " termina en " + std::to_string(player.contractWeeks) + " semanas");
        }
        if (player.wantsToLeave) {
            alerts.push_back("[Salida] " + player.name + " quiere salir del club");
        }
        if (player.promisedRole != "Sin promesa" &&
            promiseAtRisk(player, career.currentWeek)) {
            alerts.push_back("[Rol] " + player.name + " esta por debajo de la promesa " +
                             player.promisedRole + " (" +
                             promisedRoleStatus(player, career.currentWeek) + ")");
        }
    }

    if (career.boardConfidence < 35) {
        alerts.push_back("[Directiva] La confianza cae a " + std::to_string(career.boardConfidence) + "/100");
    }
    if (!career.boardMonthlyObjective.empty() &&
        boardObjectiveUnderPressure(
            career.effectiveBoardMonthlyObjectiveType(),
            career.boardMonthlyProgress,
            career.boardMonthlyTarget) &&
        career.boardMonthlyDeadlineWeek - career.currentWeek <= 2) {
        alerts.push_back("[Objetivo] " + career.boardMonthlyObjective + " queda bajo presion");
    }

    DressingRoomSnapshot dressing = dressing_room_service::buildSnapshot(*career.myTeam, career.currentWeek);
    if (dressing.socialTension >= 5) {
        alerts.push_back("[Vestuario] La tension interna sube a " + std::to_string(dressing.socialTension));
    }
    if (dressing.promiseRiskCount > 0) {
        alerts.push_back("[Promesas] " + std::to_string(dressing.promiseRiskCount) + " promesa(s) bajo presion");
    }
    if (!career.scoutingAssignments.empty()) {
        const auto& assignment = career.scoutingAssignments.front();
        alerts.push_back("[Scouting] Seguimiento activo en " + assignment.region + " para " + assignment.focusPosition);
    }
    const auto staffProfiles = staff_service::buildStaffProfiles(*career.myTeam);
    auto weakestStaff = std::min_element(staffProfiles.begin(), staffProfiles.end(), [](const staff_service::StaffProfile& left, const staff_service::StaffProfile& right) {
        return left.rating < right.rating;
    });
    if (weakestStaff != staffProfiles.end() && weakestStaff->rating <= 54) {
        alerts.push_back("[Staff] Area debil: " + weakestStaff->role + " (" + std::to_string(weakestStaff->rating) + ")");
    }
    if (alerts.empty()) {
        alerts.push_back("[Estado] No hay alertas criticas esta semana");
    }
    return alerts;
}

std::string teamConditionLabel(int averageFitness) {
    if (averageFitness >= 84) return "Alta";
    if (averageFitness >= 68) return "Media";
    return "Baja";
}

std::string teamMoraleLabel(int morale) {
    if (morale >= 72) return "Alta";
    if (morale >= 52) return "Media";
    return "Baja";
}

std::string severityLabel(int value, int high, int medium) {
    if (value >= high) return "Alta";
    if (value >= medium) return "Media";
    return "Baja";
}

bool newsMatchesFilter(const std::string& line, const std::string& filter) {
    if (filter == "Todo" || filter.empty()) return true;
    std::string lower = toLower(line);
    if (filter == "Alertas") return lower.find("alerta") != std::string::npos || lower.find("riesgo") != std::string::npos;
    if (filter == "Mercado") return lower.find("fich") != std::string::npos || lower.find("contrat") != std::string::npos || lower.find("shortlist") != std::string::npos;
    if (filter == "Resultados") {
        const bool leagueResult = lower.find("[liga]") != std::string::npos;
        const bool advancedResult = lower.find("xg ") != std::string::npos &&
                                    lower.find("arco") != std::string::npos;
        return leagueResult || advancedResult ||
               lower.find("copa") != std::string::npos ||
               lower.find("campeon") != std::string::npos ||
               lower.find("gana") != std::string::npos;
    }
    if (filter == "Lesiones") return lower.find("lesion") != std::string::npos;
    if (filter == "Contratos") return lower.find("contrato") != std::string::npos || lower.find("renov") != std::string::npos;
    return true;
}

std::string lastMatchPanelText(const Career& career, size_t maxReportLines, size_t maxEvents) {
    return match_center_service::formatLastMatchCenter(career, maxReportLines, maxEvents);
}

std::string dressingRoomPanelText(const Career& career, size_t maxAlerts) {
    return dressing_room_service::formatSnapshot(career, maxAlerts);
}

std::vector<std::string> buildFeedLines(const Career& career, const std::string& filter, size_t limit) {
    std::vector<std::string> lines;
    if (!career.lastMatchAnalysis.empty() && newsMatchesFilter(career.lastMatchAnalysis, filter)) {
        lines.push_back("[Ultimo partido] " + career.lastMatchAnalysis);
    }
    for (auto it = career.newsFeed.rbegin(); it != career.newsFeed.rend() && lines.size() < limit; ++it) {
        if (!newsMatchesFilter(*it, filter)) continue;
        lines.push_back(*it);
    }
    if (lines.empty()) lines.push_back("No hay entradas para el filtro actual.");
    return lines;
}

std::string playerStatus(const Player& player) {
    std::vector<std::string> flags;
    if (player.injured) flags.push_back("Les");
    if (player.matchesSuspended > 0) flags.push_back("Susp");
    if (player.wantsToLeave) flags.push_back("Salida");
    if (player.onLoan) flags.push_back("Prestamo");
    if (flags.empty()) return "OK";
    return joinStringValues(flags, " | ");
}

int playerSortMetric(const Player& player, int column) {
    switch (column) {
        case 1: return player.age;
        case 3: return player.skill;
        case 4: return player.potential;
        case 5: return player.happiness;
        case 6: return player.currentForm;
        case 7: return player.fitness;
        case 9: return player.contractWeeks;
        default: return player.skill;
    }
}

bool playerMatchesFilter(const Team& team, const Player& player, const std::string& filter) {
    if (filter == "Todos" || filter == "Todo" || filter.empty()) return true;
    if (filter == "Lesionados") return player.injured;
    if (filter == "XI") {
        std::vector<int> xi = team.getStartingXIIndices();
        for (int idx : xi) {
            if (idx >= 0 && idx < static_cast<int>(team.players.size()) && &team.players[static_cast<size_t>(idx)] == &player) return true;
        }
        return false;
    }
    return normalizePosition(player.position) == filter;
}

bool youthMatchesFilter(const Player& player, const std::string& filter) {
    if (player.age > 23) return false;
    if (filter == "Sub-21") return player.age <= 21;
    if (filter == "Elite") return player.age <= 21 && player.potential >= 78;
    if (filter == "Cedidos") return player.onLoan;
    if (filter == "Margen de 8 o más") return player.potential - player.skill >= 8;
    if (filter == "Sin partidos") return player.matchesPlayed == 0;
    return true;
}

// El historial conserva una ventana de semanas. La primera muestra disponible
// no siempre corresponde al comienzo de la temporada.
static const PlayerProgressPoint* youthBaseline(const Player& player, int week) {
    if (player.weeklyProgress.empty()) return nullptr;
    const auto& first = player.weeklyProgress.front();
    return first.week > 0 && first.week < week ? &first : nullptr;
}

static int youthMargin(const Player& player) {
    return std::max(0, player.potential - player.skill);
}

YouthOverview buildYouthOverview(const AppState& state, const Player* selected) {
    YouthOverview view;
    if (!state.career.myTeam) return view;
    int total = 0;
    for (const auto& player : state.career.myTeam->players) {
        if (!youthMatchesFilter(player, state.currentFilter)) continue;
        ++view.visible;
        total += player.potential;
        if (!player.matchesPlayed) ++view.withoutMatches;
    }
    if (view.visible) view.averagePotential = (total + view.visible / 2) / view.visible;
    if (!selected || !youthMatchesFilter(*selected, state.currentFilter)) return view;
    const auto& p = *selected;
    view.name = p.name;
    view.position = normalizePosition(p.position);
    view.age = p.age;
    view.skill = p.skill;
    view.potential = p.potential;
    view.matches = p.matchesPlayed;
    view.form = p.currentForm;
    if (const auto* first = youthBaseline(p, state.career.currentWeek)) {
        view.baselineWeek = first->week;
        view.skillChange = p.skill - first->skill;
    }
    const auto* plan = development::individualPlan(p, p.developmentPlan);
    view.plan = plan ? plan->label : (p.developmentPlan.empty() ? "Sin asignar" : p.developmentPlan);
    const auto advice = development::individualTrainingAdvice(p);
    const auto* suggested = development::individualPlan(p, advice.plan);
    view.unavailable = p.injured || p.matchesSuspended > 0;
    if (p.injured) view.advice = "Lesionado. Espera el alta antes de darle minutos.";
    else if (p.matchesSuspended > 0) view.advice = "Sancionado. Revisa su disponibilidad antes de convocarlo.";
    else if (p.fitness < 62) view.advice = "Físico bajo. Dale descanso antes del próximo partido.";
    else if (suggested && advice.plan != p.developmentPlan) view.advice = "Prueba el plan de " + suggested->label + " en Entrenar.";
    else if (!p.matchesPlayed) view.advice = "Dale minutos como suplente para evaluar su rendimiento.";
    else view.advice = advice.reason;
    return view;
}

static std::string expectedRoleLabel(int avg, const Player& player) {
    if (player.skill >= avg + 6) return "Titular esperado";
    if (player.potential >= player.skill + 8) return "Proyecto";
    if (player.skill >= avg - 2) return u8"Rotaci\u00f3n fuerte";
    return u8"Rotaci\u00f3n";
}

std::string expectedRoleLabel(const Team& team, const Player& player) {
    return expectedRoleLabel(team.getAverageSkill(), player);
}

std::string playerInterestLabel(const Career& career, const Team& seller, const Player& player) {
    if (!career.myTeam) return "Indefinido";
    int score = teamPrestigeScore(*career.myTeam) - teamPrestigeScore(seller);
    score += career.managerReputation / 10;
    score += player.wage < career.myTeam->budget / 35 ? 8 : -6;
    if (player.skill > career.myTeam->getAverageSkill() + 4) score += 5;
    if (score >= 18) return "Alto";
    if (score >= 6) return "Medio";
    return "Bajo";
}

std::string sellerInterestLabel(const Team& seller, const Player& player) {
    int pressure = 0;
    if (player.contractWeeks <= 18) pressure += 2;
    if (seller.players.size() > 24) pressure += 2;
    if (player.wantsToLeave) pressure += 3;
    if (pressure >= 5) return "Vendible";
    if (pressure >= 2) return "Escuchan";
    return "Resistiran";
}

std::string transferRadarLabel(const TransferTarget& target) {
    std::string prefix = target.onShortlist ? "Shortlist" : (target.urgentNeed ? "Prioridad" : "Seguimiento");
    if (target.scoutingConfidence >= 82) prefix += " exacto";
    else if (target.scoutingConfidence >= 68) prefix += " fiable";
    else if (target.scoutingConfidence >= 52) prefix += " parcial";
    else prefix += " verde";
    return prefix + " " + std::to_string(target.scoutingConfidence) + "%";
}

static constexpr char viableLoanLabel[] = u8"Cesi\u00f3n viable";

std::string transferMarketLabel(const TransferTarget& target) {
    if (target.contractRunningOut) return "Contrato corto";
    if (target.availableForLoan && target.affordabilityScore < 12) return viableLoanLabel;
    if (target.affordabilityScore >= 20) return "Viable";
    if (target.affordabilityScore >= 8) return "Coste tenso";
    return "Coste alto";
}

std::string scoutingRiskLabel(int confidence) {
    if (confidence >= 82) return "Bajo: atributos y cifras casi cerradas.";
    if (confidence >= 68) return "Medio: quedan pequenos margenes de error.";
    if (confidence >= 52) return "Alto: conviene ampliar informe antes de ofertar.";
    return "Muy alto: informe verde, datos demasiado abiertos.";
}

std::string scoutingNextStepLabel(const TransferPreviewItem& target) {
    if (target.scoutingConfidence < 60) return "Asignar scouting antes de negociar.";
    if (!target.onShortlist) return "Agregar a shortlist y seguir una semana.";
    if (target.scoutingConfidence < 82) return "Actualizar shortlist para cerrar rangos.";
    if (target.marketLabel == viableLoanLabel) return u8"Listo para intentar una cesi\u00f3n.";
    if (target.affordabilityScore < 8) return "Negociar solo si liberas salario o vendes.";
    return "Listo para oferta con perfil prudente.";
}

const Player* findPlayerByName(const Team& team, const std::string& name) {
    for (const auto& player : team.players) {
        if (player.name == name) return &player;
    }
    return nullptr;
}

int averageInt(std::initializer_list<int> values) {
    int total = 0;
    int count = 0;
    for (int value : values) {
        total += value;
        ++count;
    }
    return count == 0 ? 0 : total / count;
}

std::string ratingLabel(int value) {
    if (value >= 82) return "Elite";
    if (value >= 72) return "Muy alto";
    if (value >= 62) return "Competitivo";
    if (value >= 52) return "Correcto";
    return "Riesgo";
}

std::string minutesProfileLabel(const Team& team, const Player& player) {
    if (player.injured) return "Baja medica";
    if (player.matchesSuspended > 0) return "Suspendido";
    const int avg = team.getAverageSkill();
    if (player.skill >= avg + 7) return "Titular clave";
    if (player.skill >= avg + 2) return "Titular/rotacion alta";
    if (player.potential >= player.skill + 10 && player.age <= 22) return "Proyecto con minutos";
    return "Rotacion";
}

void addUniqueLimited(std::vector<std::string>& values, const std::string& value, size_t limit = 4) {
    if (value.empty() || values.size() >= limit) return;
    if (std::find(values.begin(), values.end(), value) == values.end()) values.push_back(value);
}

std::vector<std::string> playerStrengthLines(const Team& team, const Player& player) {
    std::vector<std::string> lines;
    const std::string role = normalizePosition(player.position);
    const int avg = team.getAverageSkill();
    if (player.skill >= avg + 6) addUniqueLimited(lines, "Nivel actual por encima de la media del plantel.");
    if (player.potential >= player.skill + 9) addUniqueLimited(lines, "Margen de crecimiento alto para plan individual.");
    if (role == "DEL" && player.attack >= 72) addUniqueLimited(lines, "Amenaza ofensiva fiable para el ultimo tercio.");
    if ((role == "DEF" || role == "ARQ") && player.defense >= 72) addUniqueLimited(lines, "Base defensiva fuerte para sostener el bloque.");
    if (role == "MED" && player.attack + player.defense >= 135) addUniqueLimited(lines, "Perfil mixto util para conectar fases.");
    if (player.professionalism >= 74) addUniqueLimited(lines, "Profesionalismo alto; responde bien al entrenamiento.");
    if (player.consistency >= 72) addUniqueLimited(lines, "Consistencia alta en semanas competitivas.");
    if (player.leadership >= 72) addUniqueLimited(lines, "Puede sostener liderazgo interno.");
    if (player.versatility >= 72 || !player.secondaryPositions.empty()) addUniqueLimited(lines, "Versatilidad para cubrir mas de una posicion.");
    if (player.currentForm >= 70) addUniqueLimited(lines, "Llega en buena forma reciente.");
    if (player.setPieceSkill >= 72) addUniqueLimited(lines, "Aporta valor en balon parado.");
    if (lines.empty()) lines.push_back("Perfil equilibrado sin fortaleza dominante clara.");
    return lines;
}

std::vector<std::string> playerWeaknessLines(const Player& player) {
    std::vector<std::string> lines;
    if (player.contractWeeks <= 12) addUniqueLimited(lines, "Contrato corto: resolver renovacion o venta.");
    if (player.happiness < 45 || player.unhappinessWeeks >= 2) addUniqueLimited(lines, "Moral baja: conviene charla individual.");
    if (player.wantsToLeave) addUniqueLimited(lines, "Quiere salir; riesgo de vestuario y mercado.");
    if (player.injured) addUniqueLimited(lines, "No disponible por lesion actual.");
    if (player.matchesSuspended > 0) addUniqueLimited(lines, "Suspendido para los proximos partidos.");
    if (player.fitness < 62 || player.fatigueLoad >= 60) addUniqueLimited(lines, "Carga fisica alta o condicion baja.");
    if (player.injuryProneness >= 70 || player.injuryHistory >= 3) addUniqueLimited(lines, "Riesgo medico elevado.");
    if (player.consistency < 50) addUniqueLimited(lines, "Consistencia irregular.");
    if (player.tacticalDiscipline < 55 || player.discipline < 55) addUniqueLimited(lines, "Disciplina tactica por mejorar.");
    if (player.adaptation < 50) addUniqueLimited(lines, "Adaptacion baja a contextos nuevos.");
    if (lines.empty()) lines.push_back("Sin debilidades urgentes detectadas por el staff.");
    return lines;
}

std::string playerStaffRecommendation(const Team& team, const Player& player) {
    if (player.injured) return "Priorizar recuperacion y bajar carga hasta alta medica.";
    if (player.contractWeeks <= 12) return "Resolver contrato antes de aumentar minutos o rechazar ofertas.";
    if (player.wantsToLeave || player.happiness < 45) return "Abrir charla individual y revisar promesas/minutos.";
    if (player.age <= 21 && player.potential >= player.skill + 10) {
        return player.skill >= team.getAverageSkill() - 2
                   ? "Dar minutos controlados y mantener plan de desarrollo."
                   : "Buscar cesion con minutos si no entra en la rotacion.";
    }
    if (player.fitness < 62 || player.fatigueLoad >= 60) return "Rotar una semana y ajustar entrenamiento fisico.";
    if (player.skill >= team.getAverageSkill() + 5) return "Usarlo como pieza central del rol actual.";
    return "Mantener seguimiento mensual y ajustar rol segun rendimiento.";
}

int playerContractRiskScore(const Player& player) {
    int risk = 0;
    if (player.contractWeeks <= 4) risk += 42;
    else if (player.contractWeeks <= 12) risk += 30;
    else if (player.contractWeeks <= 26) risk += 14;
    if (player.wantsToLeave) risk += 24;
    if (player.happiness < 45) risk += 14;
    if (player.promisedRole != "Sin promesa") {
        const int minutesPerAppearance = player.promisedRole == "Titular" ? 90 : 30;
        const int expectedMinutes = std::max(1, player.desiredStarts) * minutesPerAppearance;
        if (promisedRoleMinutesProgress(player) < expectedMinutes) risk += 8;
    }
    if (player.age <= 22 && player.potential >= player.skill + 10) risk += 6;
    return clampInt(risk, 0, 100);
}

std::string playerContractRiskLabel(int risk) {
    if (risk >= 72) return "Critico";
    if (risk >= 50) return "Alto";
    if (risk >= 28) return "Medio";
    return "Controlado";
}

std::string playerManagerDecision(const Team& team, const Player& player) {
    if (player.injured) return "Recuperar";
    if (player.contractWeeks <= 12 && (player.skill >= team.getAverageSkill() - 2 || player.potential >= 75)) return "Renovar";
    if (player.wantsToLeave && player.skill < team.getAverageSkill() + 4) return "Vender";
    if (player.age <= 21 && player.potential >= player.skill + 10 && player.skill < team.getAverageSkill() - 3) return "Ceder";
    if (player.fitness < 62 || player.fatigueLoad >= 60) return "Rotar";
    if (player.skill >= team.getAverageSkill() + 5 && player.happiness >= 45) return "Titular";
    return "Gestionar rol";
}

std::vector<std::string> playerNextMonthPlan(const Team& team, const Player& player) {
    std::vector<std::string> plan;
    const std::string decision = playerManagerDecision(team, player);
    if (decision == "Recuperar") {
        plan.push_back("Semana 1: carga baja y revision medica.");
        plan.push_back("Semana 2: reintroducir minutos solo si mejora la condicion.");
    } else if (decision == "Renovar") {
        plan.push_back("Semana 1: abrir renovacion antes de simular otra fecha.");
        plan.push_back("Semana 2: revisar promesa de rol y clausula.");
    } else if (decision == "Ceder") {
        plan.push_back("Semana 1: buscar destino con minutos reales.");
        plan.push_back("Semana 2: mantener entrenamiento individual si no sale cedido.");
    } else if (decision == "Vender") {
        plan.push_back("Semana 1: escuchar ofertas y proteger el clima del vestuario.");
        plan.push_back("Semana 2: preparar reemplazo antes de aceptar salida.");
    } else if (decision == "Rotar") {
        plan.push_back("Semana 1: bajar carga y usarlo desde el banco.");
        plan.push_back("Semana 2: volver al XI si fisico supera 68.");
    } else {
        plan.push_back("Semana 1: mantener rol actual y medir rendimiento.");
        plan.push_back("Semana 2: ajustar plan individual segun forma y rival.");
    }
    if (player.potential >= player.skill + 8) plan.push_back("Mes: priorizar desarrollo sin romper la moral por falta de minutos.");
    if (player.contractWeeks <= 26) plan.push_back("Mes: no dejar que el contrato llegue a zona de salida libre.");
    return plan;
}

std::string buildPlayerProfile(const Team& team, const Player* player, int currentWeek) {
    if (!player) return "Selecciona un jugador para abrir su ficha completa.";
    std::ostringstream out;
    const int technicalScore = averageInt({player->attack, player->defense, player->setPieceSkill, player->versatility, player->skill});
    const int mentalScore = averageInt({player->leadership, player->professionalism, player->ambition, player->consistency,
                                        player->bigMatches, player->tacticalDiscipline, player->discipline, player->adaptation});
    const int physicalScore = averageInt({player->stamina, player->fitness, std::max(1, 100 - player->fatigueLoad),
                                          std::max(1, 100 - player->injuryProneness)});
    const int contractRisk = playerContractRiskScore(*player);
    const std::vector<std::string> strengths = playerStrengthLines(team, *player);
    const std::vector<std::string> weaknesses = playerWeaknessLines(*player);
    const std::vector<std::string> nextMonthPlan = playerNextMonthPlan(team, *player);

    out << "Resumen\r\n";
    out << "#" << player->shirtNumber << "  " << player->name << " | "
        << player_identity::positionName(player->specificPosition.empty() ? player->position : player->specificPosition)
        << " | " << player->age << " anos"
        << " | Media " << player->skill
        << " | Potencial " << player->potential << "\r\n";
    const auto* training = development::individualPlan(*player, player->developmentPlan);
    const auto& label = training ? training->label : player->developmentPlan;
    out << (player->nationality.empty() ? "País sin dato" : player->nationality)
        << (player->automaticShirt ? "   ·   Dorsal automático" : "") << "\r\n";
    out << "Plan individual · " << label << "\r\n";
    out << "Rol " << player->role << " (" << player->roleDuty << ")"
        << " | Instr. " << player->individualInstruction
        << " | Promesa " << promisedRoleStatus(*player, currentWeek)
        << " | Posicion prometida " << player->promisedPosition
        << " | Pie " << player->preferredFoot << "\r\n\r\n";
    out << "Perfil staff: " << minutesProfileLabel(team, *player)
        << " | Fiabilidad " << playerReliabilityLabel(*player)
        << " | Forma " << playerFormLabel(*player) << "\r\n\r\n";
    out << "Radar FM\r\n";
    out << "Tecnico " << ratingLabel(technicalScore) << " " << technicalScore << "/100"
        << " | Mental " << ratingLabel(mentalScore) << " " << mentalScore << "/100"
        << " | Fisico " << ratingLabel(physicalScore) << " " << physicalScore << "/100"
        << " | Riesgo contrato " << playerContractRiskLabel(contractRisk) << " " << contractRisk << "/100\r\n";
    out << "Decision manager: " << playerManagerDecision(team, *player)
        << " | Encaje plantilla: " << expectedRoleLabel(team, *player)
        << " | Proximo paso: " << playerStaffRecommendation(team, *player) << "\r\n\r\n";

    out << "Atributos tecnicos\r\n";
    out << "Ataque " << player->attack
        << " | Defensa " << player->defense
        << " | Balon parado " << player->setPieceSkill
        << " | Versatilidad " << player->versatility
        << " | Lectura " << ratingLabel(technicalScore) << " (" << technicalScore << "/100)\r\n";
    out << "Atributos mentales\r\n";
    out << "Liderazgo " << player->leadership
        << " | Profesionalismo " << player->professionalism
        << " | Ambicion " << player->ambition
        << " | Consistencia " << player->consistency
        << " | Grandes citas " << player->bigMatches << "\r\n";
    out << "Personalidad " << (player->personality.empty() ? "Equilibrado" : player->personality)
        << " | Disc. tactica " << player->tacticalDiscipline
        << " | Disciplina " << player->discipline
        << " | Adaptacion " << player->adaptation
        << " | Lectura " << ratingLabel(mentalScore) << " (" << mentalScore << "/100)\r\n";
    out << "Atributos fisicos\r\n";
    out << "Resistencia " << player->stamina
        << " | Fisico " << player->fitness
        << " | Carga " << player->fatigueLoad
        << " | Prop. lesiones " << player->injuryProneness
        << " | Lectura " << ratingLabel(physicalScore) << " (" << physicalScore << "/100)\r\n\r\n";

    out << "Contrato y mercado\r\n";
    out << "Salario " << formatMoneyValue(player->wage)
        << " | Clausula " << formatMoneyValue(player->releaseClause)
        << " | Valor " << formatMoneyValue(player->value)
        << " | Semanas restantes " << player->contractWeeks << "\r\n";
    out << "Estado " << playerStatus(*player)
        << " | Desea salir: " << (player->wantsToLeave ? "Si" : "No");
    if (player->onLoan) {
        out << " | Cedido por " << (player->parentClub.empty() ? "-" : player->parentClub)
            << " | Restan " << player->loanWeeksRemaining << " sem";
    }
    out << "\r\n\r\n";

    out << "Rendimiento temporada\r\n";
    out << "PJ " << player->matchesPlayed
        << " | Minutos " << player->minutesThisSeason
        << " | Titularidades " << player->startsThisSeason
        << " / deseadas " << player->desiredStarts
        << " | Goles " << player->goals
        << " | Asistencias " << player->assists << "\r\n";
    if (player->contractAppearanceBonus > 0 || player->contractGoalBonus > 0 ||
        player->contractCleanSheetBonus > 0) {
        out << "Cláusulas: partido " << formatMoneyValue(player->contractAppearanceBonus)
            << " · gol " << formatMoneyValue(player->contractGoalBonus)
            << " · valla invicta " << formatMoneyValue(player->contractCleanSheetBonus)
            << " · ascenso " << formatMoneyValue(player->contractPromotionBonus)
            << " · título " << formatMoneyValue(player->contractTitleBonus) << "\r\n";
    }
    out << "Forma " << player->currentForm
        << " (" << playerFormLabel(*player) << ")"
        << " | Moral " << player->happiness
        << " | Momento " << player->moraleMomentum
        << " | Quimica " << player->chemistry << "\r\n\r\n";

    out << "Plan de desarrollo\r\n";
    out << "Plan " << label
        << " | Grupo " << player->socialGroup
        << " | Posiciones secundarias " << (player->secondaryPositions.empty() ? "-" : joinStringValues(player->secondaryPositions, ", ")) << "\r\n";
    out << "Rasgos " << (player->traits.empty() ? "-" : joinStringValues(player->traits, ", ")) << "\r\n\r\n";
    out << "Plan 30 dias\r\n";
    for (const std::string& line : nextMonthPlan) out << "- " << line << "\r\n";
    out << "\r\n";

    out << "Trayectoria en esta carrera\r\n" << player_identity::history(*player) << "\r\n\r\n";
    if (!player->seasonHistory.empty()) {
        const auto& previous = player->seasonHistory.back();
        out << "Ultima temporada archivada: T" << previous.season
            << " · PJ " << previous.matches
            << " · Tit " << previous.starts
            << " · Goles " << previous.goals
            << " · Asistencias " << previous.assists << "\r\n\r\n";
    }
    out << "Disponibilidad e historial\r\n";
    out << "Lesiones previas " << player->injuryHistory
        << " | Amarillas " << player->seasonYellowCards
        << " | Acumulacion " << player->yellowAccumulation
        << " | Rojas " << player->seasonRedCards << "\r\n";
    const auto medicalStatuses = medical_service::buildMedicalStatuses(team);
    auto medical = std::find_if(medicalStatuses.begin(), medicalStatuses.end(), [&](const medical_service::MedicalStatus& status) {
        return status.playerName == player->name;
    });
    out << "Aporte relativo: " << expectedRoleLabel(team, *player) << "\r\n";
    out << "Centro medico\r\n";
    if (medical != medicalStatuses.end()) {
        out << medical->diagnosis
            << " | carga " << medical->workloadRisk
            << " | recaida " << medical->relapseRisk
            << " | " << medical->recommendation;
        if (medical->weeksOut > 0) out << " | baja " << medical->weeksOut << " sem";
    } else {
        out << "Sin alertas medicas relevantes";
    }
    out << "\r\n\r\nInforme del staff\r\n";
    out << "Fortalezas\r\n";
    for (const std::string& line : strengths) out << "- " << line << "\r\n";
    out << "Debilidades\r\n";
    for (const std::string& line : weaknesses) out << "- " << line << "\r\n";
    out << "Recomendacion\r\n";
    out << playerStaffRecommendation(team, *player);
    return out.str();
}

ListPanelModel buildTeamStatusModel(const Career& career) {
    ListPanelModel model;
    model.title = "TeamStatusPanel";
    model.columns = {{L"Indicador", 160}, {L"Estado", 100}, {L"Detalle", 300}};
    if (!career.myTeam) {
        const int profileIndex = career.activeHumanManagerIndex;
        const bool unemployedCareer =
            profileIndex >= 0 &&
            profileIndex < static_cast<int>(career.humanManagers.size()) &&
            career.humanManagers[static_cast<size_t>(profileIndex)].teamName.empty() &&
            career.getActiveTeamCount() > 0 &&
            !career.schedule.empty();

        if (unemployedCareer) {
            model.rows.push_back({
                "Estado general",
                "Desempleado",
                "Carrera activa sin club. Consulta Directiva para buscar oportunidades."
            });
        } else {
            model.rows.push_back({
                "Estado general",
                "Sin datos",
                "No hay carrera activa. Crea una nueva partida para comenzar."
            });
        }
        return model;
    }

    const Team& team = *career.myTeam;
    const DressingRoomSnapshot dressing = dressing_room_service::buildSnapshot(team, career.currentWeek);
    int injured = 0;
    int suspended = 0;
    int lowMorale = 0;
    int lowFitness = 0;
    int fitnessTotal = 0;
    int fatigueLoad = 0;
    for (const auto& player : team.players) {
        fitnessTotal += player.fitness;
        fatigueLoad += player.fatigueLoad;
        if (player.injured) ++injured;
        if (player.matchesSuspended > 0) ++suspended;
        if (player.happiness < 45) ++lowMorale;
        if (player.fitness < 62 || player.fatigueLoad >= 60) ++lowFitness;
    }
    int squadSize = std::max(1, static_cast<int>(team.players.size()));
    int averageFitness = fitnessTotal / squadSize;
    int averageLoad = fatigueLoad / squadSize;
    const bool congestedWeek = isCongestedWeek(career);
    const bool needsRecovery = injured > 0 || lowFitness >= 3 || averageLoad >= 60;
    const std::string physicalAction = needsRecovery
        ? "Bajar carga, rotar y priorizar Recuperacion antes de simular."
        : (congestedWeek || lowFitness >= 1 || averageLoad >= 40
            ? "Microciclo corto: vigilar minutos y evitar acumular otra carga alta."
            : "Carga sostenible: mantener el plan y revisar el fisico antes del partido.");
    const std::string weeklyPlanDetail = congestedWeek
        ? "Semana congestionada: el calendario recomienda sesiones mas conservadoras."
        : "Semana regular: hay margen para completar el microciclo de preparacion.";

    model.rows.push_back({"Fatiga", teamConditionLabel(averageFitness), "Promedio fisico " + std::to_string(averageFitness) + " / 100"});
    model.rows.push_back({"Moral", teamMoraleLabel(team.morale), "Moral colectiva " + std::to_string(team.morale) + " / 100"});
    model.rows.push_back({"Lesionados", severityLabel(injured, 3, 1), std::to_string(injured) + " jugadores fuera"});
    model.rows.push_back({"Suspendidos", severityLabel(suspended, 2, 1), std::to_string(suspended) + " jugadores sancionados"});
    model.rows.push_back({"Carga alta", severityLabel(lowFitness, 4, 2), std::to_string(lowFitness) + " jugadores con fisico bajo"});
    model.rows.push_back({"Vestuario", severityLabel(lowMorale, 4, 2), std::to_string(lowMorale) + " jugadores con moral baja"});
    model.rows.push_back({"Carga acumulada", severityLabel(averageLoad, 65, 40), "Promedio de carga " + std::to_string(averageLoad) + " / 100"});
    model.rows.push_back({"Plan semanal", team.trainingFocus.empty() ? "Balanceado" : team.trainingFocus, weeklyPlanDetail});
    model.rows.push_back({"Siguiente accion", needsRecovery ? "Recuperar" : (congestedWeek ? "Rotar" : "Mantener"), physicalAction});
    model.rows.push_back({"Promesas", severityLabel(static_cast<int>(career.activePromises.size()), 3, 1), std::to_string(career.activePromises.size()) + " compromisos activos"});
    model.rows.push_back({"Conflictos", severityLabel(dressing.conflictCount, 3, 1), std::to_string(dressing.conflictCount) + " focos de tension interna"});
    return model;
}

ListPanelModel buildLeagueTableModel(const Career& career, const std::string& filter) {
    ListPanelModel model;
    model.title = "LeagueTableView";
    model.columns = {
        {L"Pos", 46}, {L"Equipo", 220}, {L"PJ", 48}, {L"G", 40}, {L"E", 40},
        {L"P", 40}, {L"GF", 46}, {L"GC", 46}, {L"DG", 48}, {L"PTS", 52}, {L"Forma", 96}
    };
    if (!career.myTeam) return model;

    LeagueTable table = filter == "Tabla general" ? career.leagueTable : buildRelevantCompetitionTable(career);
    table.sortTable();
    for (size_t i = 0; i < table.teams.size(); ++i) {
        Team* team = table.teams[i];
        if (!team) continue;
        int played = team->wins + team->draws + team->losses;
        int diff = team->goalsFor - team->goalsAgainst;
        std::string name = team->name;
        if (team == career.myTeam) name += " *";
        std::string form = team->morale >= 70 ? "Alta" : (team->morale >= 50 ? "Mixta" : "Baja");
        model.rows.push_back({
            std::to_string(i + 1), name, std::to_string(played), std::to_string(team->wins), std::to_string(team->draws),
            std::to_string(team->losses), std::to_string(team->goalsFor), std::to_string(team->goalsAgainst),
            std::to_string(diff), std::to_string(team->points), form
        });
    }
    return model;
}

ListPanelModel buildInjuryModel(const Career& career) {
    ListPanelModel model;
    model.title = "InjuryListWidget";
    model.columns = {{L"Jugador", 220}, {L"Tipo", 120}, {L"Sem", 50}, {L"Riesgo", 60}, {L"Nota", 220}};
    if (!career.myTeam) return model;
    for (const auto& status : medical_service::buildMedicalStatuses(*career.myTeam)) {
        model.rows.push_back({
            status.playerName,
            status.diagnosis,
            status.weeksOut > 0 ? std::to_string(status.weeksOut) : "-",
            std::to_string(status.relapseRisk),
            status.recommendation
        });
    }
    if (model.rows.empty()) {
        model.rows.push_back({"No hay alertas medicas", "-", "-", "-", "Plantilla completa y disponible"});
    }
    return model;
}

ListPanelModel buildFixtureModel(const Career& career, int limit, bool currentRound) {
    ListPanelModel model;
    model.title = "FixtureListView";
    if (currentRound) {
        model.columns = {{L"Fecha y hora", 218}, {L"Resultado", 110}, {L"Partido", 360}, {L"Estadio", 275}, {L"Comp", 145}};
    } else if (!career.myTeam) {
        model.columns = {{L"Fecha y hora", 218}, {L"Comp", 120}, {L"Partido", 340}, {L"Estadio", 275}, {L"Estado", 135}};
    } else {
        model.columns = {{L"Fecha y hora", 218}, {L"Comp", 120}, {L"Rival", 220}, {L"Estadio", 250}, {L"Estado", 136}};
    }
    model.rows = buildFixtureRows(career, limit, currentRound);
    if (model.rows.empty()) {
        model.rows.push_back({"-", "-", "No hay partidos programados", "-", "-"});
    }
    return model;
}

ListPanelModel buildSquadUnitModel(const Team& team) {
    ListPanelModel model;
    model.title = "SquadUnitOverview";
    model.columns = {{L"Linea", 90}, {L"Jug.", 50}, {L"Media", 60}, {L"Pot", 60}, {L"Fisico", 70}, {L"Estado", 120}};

    struct Acc {
        int count = 0;
        int skill = 0;
        int potential = 0;
        int fitness = 0;
        int warnings = 0;
    };
    std::map<std::string, Acc> groups;
    for (const auto& player : team.players) {
        std::string key = normalizePosition(player.position);
        Acc& acc = groups[key];
        acc.count++;
        acc.skill += player.skill;
        acc.potential += player.potential;
        acc.fitness += player.fitness;
        if (player.injured || player.fitness < 60 || player.happiness < 45) acc.warnings++;
    }
    for (const auto& entry : groups) {
        const Acc& acc = entry.second;
        if (acc.count == 0) continue;
        model.rows.push_back({
            entry.first,
            std::to_string(acc.count),
            std::to_string(acc.skill / acc.count),
            std::to_string(acc.potential / acc.count),
            std::to_string(acc.fitness / acc.count),
            acc.warnings > 0 ? std::to_string(acc.warnings) + " alertas" : "Estable"
        });
    }
    return model;
}

ListPanelModel buildPlayerTableModel(AppState& state, bool youthOnly) {
    ListPanelModel model;
    model.title = youthOnly ? "YouthPlayerTableView" : "PlayerTableView";
    if (youthOnly) {
        model.columns = {{L"Jugador", 164}, {L"Edad", 48}, {L"Pos", 42}, {L"Media", 57},
                         {L"Pot", 43}, {L"Margen", 69}, {L"Evol.", 53}, {L"PJ", 35}};
        if (!state.career.myTeam) state.selectedPlayerName.clear();
    } else model.columns = {
        {L"Nombre", 188}, {L"Edad", 54}, {L"Nº / Pos", 84}, {L"Media", 58}, {L"Pot", 58},
        {L"Moral", 60}, {L"Forma", 60}, {L"Fisico", 60}, {L"Salario", 92}, {L"Contrato", 66},
        {L"Decision", 98}, {L"Estado", 120}
    };
    if (!state.career.myTeam) return model;

    Team& team = *state.career.myTeam;
    std::vector<const Player*> players;
    for (const auto& player : team.players) {
        bool visible = youthOnly ? youthMatchesFilter(player, state.currentFilter) : playerMatchesFilter(team, player, state.currentFilter);
        if (visible) players.push_back(&player);
    }
    const auto order = youthOnly ? state.youthSort : state.squadSort;
    const auto change = [&](const Player& player) -> std::optional<int> {
        const auto* first = youthBaseline(player, state.career.currentWeek);
        if (!first) return std::nullopt;
        return player.skill - first->skill;
    };
    std::sort(players.begin(), players.end(), [&](const Player* left, const Player* right) {
        const auto before = [&](const auto& a, const auto& b) {
            if (a == b && youthOnly) return left->name < right->name;
            return order.ascending ? a < b : b < a;
        };
        if (order.column == 0) return before(left->name, right->name);
        if (order.column == 2) return before(normalizePosition(left->position), normalizePosition(right->position));
        if (order.column == 8) return before(left->wage, right->wage);
        if (youthOnly) {
            if (order.column == 5) return before(youthMargin(*left), youthMargin(*right));
            if (order.column == 6) {
                const auto a = change(*left), b = change(*right);
                if (a.has_value() != b.has_value()) return a.has_value();
                return before(a, b);
            }
            if (order.column == 7) return before(left->matchesPlayed, right->matchesPlayed);
        }
        return before(playerSortMetric(*left, order.column), playerSortMetric(*right, order.column));
    });

    if (std::none_of(players.begin(), players.end(), [&](const Player* p) {
            return p->name == state.selectedPlayerName;
        })) {
        state.selectedPlayerName = players.empty() ? "" : players.front()->name;
    }

    for (const Player* player : players) {
        if (youthOnly) {
            const auto delta = change(*player);
            const auto points = [](int value) { return (value > 0 ? "+" : "") + std::to_string(value); };
            model.rows.push_back({player->name, std::to_string(player->age), normalizePosition(player->position),
                                  std::to_string(player->skill), std::to_string(player->potential),
                                  points(youthMargin(*player)), delta ? points(*delta) : "—",
                                  std::to_string(player->matchesPlayed)});
            continue;
        }
        model.rows.push_back({
            player->name,
            std::to_string(player->age),
            std::to_string(player->shirtNumber) + " / " + (player->specificPosition.empty()
                ? normalizePosition(player->position) : player->specificPosition),
            std::to_string(player->skill),
            std::to_string(player->potential),
            std::to_string(player->happiness),
            std::to_string(player->currentForm),
            std::to_string(player->fitness),
            formatMoneyValue(player->wage),
            std::to_string(player->contractWeeks),
            playerManagerDecision(team, *player),
            playerStatus(*player)
        });
    }
    if (!youthOnly && model.rows.empty()) {
        model.rows.push_back({"Sin jugadores", "-", "-", "-", "-", "-", "-", "-", "-", "-", "-", "-"});
    }
    return model;
}

ListPanelModel buildComparisonModel(const Career& career, const Player* selected) {
    ListPanelModel model;
    model.title = "PlayerComparisonPanel";
    model.columns = {{L"Campo", 120}, {L"Seleccionado", 120}, {L"Referencia", 120}, {L"Mercado", 120}};
    if (!career.myTeam || !selected) {
        model.rows.push_back({"Comparador", "-", "-", "-"});
        return model;
    }

    const Player* reference = nullptr;
    const Player* market = nullptr;
    for (const auto& player : career.myTeam->players) {
        if (&player == selected) continue;
        if (normalizePosition(player.position) != normalizePosition(selected->position)) continue;
        if (!reference || player.skill > reference->skill) reference = &player;
    }
    for (const auto& team : career.allTeams) {
        if (&team == career.myTeam) continue;
        for (const auto& player : team.players) {
            if (normalizePosition(player.position) != normalizePosition(selected->position)) continue;
            if (!market || player.skill > market->skill) market = &player;
        }
    }

    model.rows.push_back({"Edad", std::to_string(selected->age), reference ? std::to_string(reference->age) : "-", market ? std::to_string(market->age) : "-"});
    model.rows.push_back({"Media", std::to_string(selected->skill), reference ? std::to_string(reference->skill) : "-", market ? std::to_string(market->skill) : "-"});
    model.rows.push_back({"Potencial", std::to_string(selected->potential), reference ? std::to_string(reference->potential) : "-", market ? std::to_string(market->potential) : "-"});
    model.rows.push_back({"Forma", std::to_string(selected->currentForm), reference ? std::to_string(reference->currentForm) : "-", market ? std::to_string(market->currentForm) : "-"});
    model.rows.push_back({"Disciplina", std::to_string(selected->discipline), reference ? std::to_string(reference->discipline) : "-", market ? std::to_string(market->discipline) : "-"});
    model.rows.push_back({"Adaptacion", std::to_string(selected->adaptation), reference ? std::to_string(reference->adaptation) : "-", market ? std::to_string(market->adaptation) : "-"});
    model.rows.push_back({"Prop. lesiones", std::to_string(selected->injuryProneness), reference ? std::to_string(reference->injuryProneness) : "-", market ? std::to_string(market->injuryProneness) : "-"});
    model.rows.push_back({"Valor", formatMoneyValue(selected->value), reference ? formatMoneyValue(reference->value) : "-", market ? formatMoneyValue(market->value) : "-"});
    model.rows.push_back({"Salario", formatMoneyValue(selected->wage), reference ? formatMoneyValue(reference->wage) : "-", market ? formatMoneyValue(market->wage) : "-"});
    return model;
}

ListPanelModel buildTransferPipelineModel(const Career& career) {
    ListPanelModel model;
    model.title = "TransferPipeline";
    model.columns = {{L"Tipo", 100}, {L"Jugador", 180}, {L"Club", 180}, {L"Detalle", 260}, {L"Monto", 120}};
    if (!career.myTeam) return model;

    for (const auto& move : career.pendingTransfers) {
        std::string type = move.loan ? "Prestamo" : (move.preContract ? "Precontrato" : "Pendiente");
        std::ostringstream detail;
        detail << "T" << move.effectiveSeason;
        if (move.contractWeeks > 0) detail << " | " << move.contractWeeks << " sem";
        if (!move.promisedRole.empty()) detail << " | " << move.promisedRole;
        model.rows.push_back({type, move.playerName, move.fromTeam + " -> " + move.toTeam, detail.str(),
                              formatMoneyValue(move.fee > 0 ? move.fee : move.wage)});
    }
    if (model.rows.empty()) {
        model.rows.push_back({"Info", "-", career.myTeam->name, "No hay movimientos pendientes.", "-"});
    }
    return model;
}

const std::vector<std::string>& transferFilterOptions() {
    static const std::vector<std::string> options = {
        "Todos", "ARQ", "DEF", "MED", "DEL", "Sub-23", "Potencial 75+", "Precio accesible",
        "Salario bajo", "Shortlist", "Contrato corto", u8"Posible cesi\u00f3n"
    };
    return options;
}

TransferFilters activeTransferFilters(const AppState& state) {
    if (state.globalSearchActive) return {{}, state.globalSearchQuery};
    if (state.currentFilter == kCombinedTransferFilter) return state.combinedTransferFilters;
    if (state.currentFilter == "Todos") return {};
    return {{state.currentFilter}, {}};
}

namespace {

bool availableInMarket(const Career& career, const Team& seller, const Player& player) {
    return &seller != career.myTeam && player.age <= 35 && !player.onLoan &&
           !transfer_market::hasPendingPreContract(career, seller.name, player.name);
}

TransferPreviewItem marketPreview(const Career& career, const ClubTransferStrategy& strategy,
                                  const Team& seller, const Player& player, const TransferTarget& target) {
    return {
        player.name,
        normalizePosition(player.position),
        player.age,
        player.skill,
        player.potential,
        transfer_briefing::scoutingAttributeLabel(player.skill, target.scoutingConfidence),
        transfer_briefing::scoutingAttributeLabel(player.potential, target.scoutingConfidence),
        target.expectedFee,
        target.expectedWage,
        target.expectedAgentFee,
        transfer_briefing::scoutingMoneyLabel(target.expectedFee, target.scoutingConfidence),
        transfer_briefing::scoutingMoneyLabel(target.expectedWage, target.scoutingConfidence),
        transfer_briefing::scoutingMoneyLabel(target.expectedAgentFee, target.scoutingConfidence),
        seller.name,
        transferRadarLabel(target),
        transferMarketLabel(target),
        expectedRoleLabel(strategy.averageStarterSkill, player),
        target.scoutingNote,
        manager_advice::buildTransferCompetitionLabel(career, seller, player, target),
        manager_advice::buildTransferActionLabel(career, seller, player, target),
        manager_advice::buildTransferPackageLabel(target),
        target.onShortlist,
        target.urgentNeed,
        target.scoutingConfidence,
        target.affordabilityScore,
        target.totalScore,
        target.contractRunningOut,
        target.availableForLoan,
        player.contractWeeks
    };
}

}  // namespace

std::optional<TransferPreviewItem> transferPreviewFor(const Career& career, const TransferReference& ref) {
    if (!career.myTeam || ref.empty()) return std::nullopt;
    const Team* seller = career.findTeamByName(ref.club);
    const Player* player = seller ? findPlayerByName(*seller, ref.player) : nullptr;
    if (!player || !availableInMarket(career, *seller, *player)) return std::nullopt;
    const auto strategy = ai_transfer_manager::buildClubTransferStrategy(career, *career.myTeam);
    const auto target = ai_transfer_manager::evaluateTarget(career, *career.myTeam, *seller, *player, strategy);
    return marketPreview(career, strategy, *seller, *player, target);
}

std::optional<PlayerSheet> selectedPlayerSheet(const AppState& state) {
    const Career& career = state.career;
    const bool market = state.currentPage == GuiPage::Transfers;
    if (!career.myTeam || state.actionInProgress || state.simulationProgressActive ||
        (!market && state.currentPage != GuiPage::Squad && state.currentPage != GuiPage::Youth)) {
        return std::nullopt;
    }
    const Team* team = market ? career.findTeamByName(state.selectedTransferClub) : career.myTeam;
    const auto& name = market ? state.selectedTransferPlayer : state.selectedPlayerName;
    const Player* p = team && !name.empty() ? findPlayerByName(*team, name) : nullptr;
    if (!p) return std::nullopt;

    PlayerSheet sheet;
    sheet.name = p->name;
    sheet.club = team->name;
    sheet.position = normalizePosition(p->position);
    sheet.shirtNumber = p->shirtNumber;
    sheet.nationality = p->nationality;
    sheet.specificPosition = player_identity::positionName(p->specificPosition.empty()?sheet.position:p->specificPosition);
    for (const auto& role:p->secondaryPositions) {
        if (!sheet.alternatives.empty()) sheet.alternatives += "  ·  ";
        sheet.alternatives += role;
    }
    sheet.clubs = player_identity::history(*p);
    sheet.age = p->age;
    if (market) {
        if (state.currentModel.selectedTransferIndex < 0) return std::nullopt;
        const auto preview = transferPreviewFor(career, {team->name, name});
        if (!preview) return std::nullopt;
        sheet.confidence = preview->scoutingConfidence;
        sheet.role = preview->expectedRole;
    } else {
        sheet.role = p->role;
        const auto* plan = development::individualPlan(*p, p->developmentPlan);
        sheet.trainingPlan = plan ? plan->label : p->developmentPlan;
    }
    // Aplicar el mismo margen del radar a todo el informe, incluido el historial.
    const auto rating = [&](int value) {
        return market ? transfer_briefing::scoutingAttributeRange(value, sheet.confidence)
                      : PlayerSheet::Rating{value, value};
    };
    sheet.potential = rating(p->potential);
    sheet.attributes = {
        {L"Ataque", rating(p->attack)}, {L"Defensa", rating(p->defense)},
        {L"Bal\u00f3n parado", rating(p->setPieceSkill)}, {L"Resistencia", rating(p->stamina)},
        {L"Liderazgo", rating(p->leadership)}, {L"Consistencia", rating(p->consistency)},
        {L"Disc. t\u00e1ctica", rating(p->tacticalDiscipline)}
    };
    for (const auto& point : p->weeklyProgress) {
        if (point.week < career.currentWeek) {
            sheet.progress.push_back({point.week, rating(point.skill), rating(point.form)});
        }
    }
    sheet.progress.push_back({career.currentWeek, rating(p->skill), rating(p->currentForm)});
    const auto addSeason = [&](const PlayerSeasonStats& s) {
        sheet.seasons.push_back({s.season, s.matches, s.starts, s.goals, s.assists, s.yellowCards,
                                 s.redCards, rating(s.skill)});
    };
    addSeason(player_dev::seasonStats(*p, career.currentSeason));
    for (auto it = p->seasonHistory.rbegin(); it != p->seasonHistory.rend(); ++it) {
        if (it->season < career.currentSeason) addSeason(*it);
    }
    return sheet;
}

std::vector<TransferPreviewItem> buildTransferTargets(const Career& career,
                                                      const ClubTransferStrategy& strategy,
                                                      const TransferFilters& filters) {
    std::vector<TransferPreviewItem> rows;
    if (!career.myTeam) return rows;
    const Team& buyer = *career.myTeam;
    const auto& searchQuery = filters.query;
    std::map<std::string, std::set<std::string>> searchMatches;
    if (!searchQuery.empty()) {
        for (const auto& result : global_search::PlayerSearchEngine::search(searchQuery)) {
            searchMatches[result.clubName].insert(result.playerName);
        }
    }

    const auto includes = [&](const char* filter) {
        return std::find(filters.criteria.begin(), filters.criteria.end(), filter) != filters.criteria.end();
    };
    const bool young = includes("Sub-23"), promising = includes("Potencial 75+");
    const bool shortlisted = includes("Shortlist"), shortContract = includes("Contrato corto");
    const bool loan = includes(u8"Posible cesi\u00f3n");
    const bool affordable = includes("Precio accesible"), lowWage = includes("Salario bajo");
    std::string position;
    for (const auto pos : {"ARQ", "DEF", "MED", "DEL"}) {
        if (includes(pos)) position = pos;
    }
    for (const auto& seller : career.allTeams) {
        if (&seller == career.myTeam) continue;
        const auto matches = searchMatches.find(seller.name);
        if (!searchQuery.empty() && matches == searchMatches.end()) continue;
        for (const auto& player : seller.players) {
            if (matches != searchMatches.end() && !matches->second.count(player.name)) continue;
            if (young && player.age > 23) continue;
            if (promising && player.potential < 75) continue;
            if (!position.empty() && position != normalizePosition(player.position)) continue;
            if (!availableInMarket(career, seller, player)) continue;

            const TransferTarget target = ai_transfer_manager::evaluateTarget(career, buyer, seller, player, strategy);
            if (shortlisted && !target.onShortlist) continue;
            if (shortContract && !target.contractRunningOut) continue;
            if (loan && !target.availableForLoan) continue;
            if (affordable && target.expectedFee + target.expectedAgentFee > strategy.maxTransferBudget) continue;
            if (lowWage && target.expectedWage > strategy.maxWageBudget) continue;
            rows.push_back(marketPreview(career, strategy, seller, player, target));
        }
    }

    std::sort(rows.begin(), rows.end(), [](const TransferPreviewItem& left, const TransferPreviewItem& right) {
        if (left.onShortlist != right.onShortlist) return left.onShortlist > right.onShortlist;
        if (left.urgentNeed != right.urgentNeed) return left.urgentNeed > right.urgentNeed;
        if (left.totalScore != right.totalScore) return left.totalScore > right.totalScore;
        return left.expectedFee + left.expectedAgentFee < right.expectedFee + right.expectedAgentFee;
    });
    return rows;
}


}  // namespace gui_win32

#endif



