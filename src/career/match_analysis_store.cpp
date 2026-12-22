#include "competition/competition.h"
#include <fstream>
#include <map>
#include "utils/utils.h"
#include "career/match_analysis_store.h"
#include "career/club_management.h"
#include "career/season_cup.h"
#include "career/preseason.h"

#include "career/match_center_service.h"
#include "career/career_support.h"

#include <algorithm>
#include <sstream>

using namespace std;

namespace {

string buildCompactXgText(double xg) {
    ostringstream out;
    out.setf(ios::fixed);
    out.precision(1);
    out << xg;
    return out.str();
}

void appendSection(ostringstream& out,
                   const string& title,
                   const vector<string>& lines,
                   size_t limit) {
    if (lines.empty() || limit == 0) return;
    out << title << "\r\n";
    const size_t count = min(limit, lines.size());
    for (size_t i = 0; i < count; ++i) {
        out << "- " << lines[i] << "\r\n";
    }
}

}  // namespace

namespace {

// FOOTBALLITO_WORLD_CAPTURE_1420
std::vector<std::string> footballitoWorldCsv1420(
    const std::string& line
) {
    std::vector<std::string> fields;
    std::string current;
    bool quoted = false;

    for (size_t i = 0; i < line.size(); ++i) {
        const char ch = line[i];

        if (ch == '"') {
            if (quoted && i + 1 < line.size() &&
                line[i + 1] == '"') {
                current.push_back('"');
                ++i;
            } else {
                quoted = !quoted;
            }
        } else if (ch == ',' && !quoted) {
            fields.push_back(current);
            current.clear();
        } else {
            current.push_back(ch);
        }
    }

    fields.push_back(current);
    return fields;
}

std::string footballitoWorldStadium1420(
    const std::string& divisionId,
    const std::string& homeClub
) {
    static const std::map<std::string, std::string> stadiums = [] {
        std::map<std::string, std::string> result;

        std::ifstream file(resolveProjectPath(
            "data/configs/stadium_registry.csv"
        ));

        std::string line;
        if (!std::getline(file, line)) return result;

        while (std::getline(file, line)) {
            const auto fields = footballitoWorldCsv1420(line);

            if (fields.size() < 5 ||
                fields[2].empty() || fields[4].empty()) {
                continue;
            }

            result.emplace(
                fields[0] + "|" + fields[2],
                fields[4]
            );
        }

        return result;
    }();

    const auto exact = stadiums.find(
        divisionId + "|" + homeClub
    );

    if (exact != stadiums.end()) {
        return exact->second;
    }

    // Tras un ascenso o descenso solo se acepta una coincidencia inequívoca.
    const std::string* fallback = nullptr;
    for (const auto& entry : stadiums) {
        const size_t separator = entry.first.find('|');

        if (separator != std::string::npos &&
            entry.first.substr(separator + 1) == homeClub) {
            if (fallback) return "No registrado";
            fallback = &entry.second;
        }
    }

    return fallback ? *fallback : "No registrado";
}

} // namespace
std::string club_management::stadiumName(const Career& career,const Team& team) {
    const auto& custom=club(career,team).ground.name;
    return custom.empty() ? footballitoWorldStadium1420(team.division,team.name) : custom;
}

static std::string footballitoWorldGroup1423(
    Career& career,
    const Team& home,
    const Team& away,
    bool cupMatch
) {
    // FOOTBALLITO_GROUP_HISTORY_1423
    if (cupMatch) {
        return "";
    }

    const auto teams = career.getDivisionTeams(home.division);
    const int count = static_cast<int>(teams.size());

    if (!competitionUsesGroupStage(home.division, count)) {
        return "";
    }

    const int split =
        getCompetitionConfig(home.division).groups.groupSize;

    if (split <= 0 || split >= count) {
        return "";
    }

    int homeIndex = -1;
    int awayIndex = -1;

    for (int i = 0; i < count; ++i) {
        if (teams[static_cast<size_t>(i)] == &home) {
            homeIndex = i;
        }

        if (teams[static_cast<size_t>(i)] == &away) {
            awayIndex = i;
        }
    }

    if (homeIndex < 0 || awayIndex < 0) {
        return "";
    }

    if (homeIndex < split && awayIndex < split) {
        return "Grupo Norte";
    }

    if (homeIndex >= split && awayIndex >= split) {
        return "Grupo Sur";
    }

    // No etiquetar erroneamente un cruce entre grupos.
    return "Intergrupo";
}
namespace career_match_analysis {

void storeMatchAnalysis(Career& career,
                        const Team& home,
                        const Team& away,
                        const MatchResult& result,
                        bool cupMatch) {
    // FOOTBALLITO_WORLD_CAPTURE_1420
    WorldMatchRecord world{};
    const int friendly = cupMatch ? 0 : footballito_calendar::friendlyNumber(career);
    const string competition = friendly ? "Amistoso" : cupMatch ? season_cup::label(career) : "Liga";
    world.season = career.currentSeason;
    world.week = career.currentWeek;
    world.round = career.cups.playingSuper ? career.cups.playingSuper :
        career.cups.playingLeague ? career.cups.playingLeague :
        career.cups.playingNational ? career.cups.playingNational :
        friendly ? friendly : cupMatch ? career.cupRound : career.currentWeek;

    world.playedDate =
        std::to_string(career.currentDate.day) + "/" +
        std::to_string(career.currentDate.month) + "/" +
        std::to_string(career.currentDate.year);

    world.divisionId = home.division;
    world.groupLabel = !career.cups.phase.empty() ? career.cups.phase : cupMatch && career.cups.national
        ? season_cup::stage(static_cast<int>(career.cupRemainingTeams.size()))
        : friendly ? "Pretemporada" : footballitoWorldGroup1423(career, home, away, cupMatch);
    world.competition = competition;
    world.homeTeam = home.name;
    world.awayTeam = away.name;
    world.homeGoals = result.homeGoals;
    world.awayGoals = result.awayGoals;
    world.neutralVenue = cupMatch && (!career.cups.playingLeague || career.cups.playingLeague==9 || career.cups.playingNational==13);
    world.verdict = result.verdict;

    // FOOTBALLITO_WORLD_REPORT_1434
    // Guardar estadisticas reales antes de salir
    // por la condicion de equipo no dirigido.
    world.hasDetailedReport = true;
    world.homeShots = result.homeShots;
    world.awayShots = result.awayShots;
    world.homePossession = result.homePossession;
    world.awayPossession = result.awayPossession;
    world.homeCorners = result.homeCorners;
    world.awayCorners = result.awayCorners;
    world.homeSubstitutions = result.homeSubstitutions;
    world.awaySubstitutions = result.awaySubstitutions;

    // FOOTBALLITO_WORLD_CAPTURE_1454N2
    // Capturar valores reales, sin recalcular partidos.
    world.hasAdvancedStatistics = true;
    world.homeShotsOnTarget = result.stats.homeShotsOnTarget;
    world.awayShotsOnTarget = result.stats.awayShotsOnTarget;
    world.homeExpectedGoalsTenths = static_cast<int>(
        (result.stats.homeExpectedGoals < 0.0
             ? 0.0 : result.stats.homeExpectedGoals) * 10.0 + 0.5
    );
    world.awayExpectedGoalsTenths = static_cast<int>(
        (result.stats.awayExpectedGoals < 0.0
             ? 0.0 : result.stats.awayExpectedGoals) * 10.0 + 0.5
    );

    world.weather = result.weather;
    world.playerOfMatch = result.report.playerOfTheMatch;
    world.events = result.events;
    world.reportLines = result.reportLines;

    world.stadiumName = career.cups.playingSuper ? domestic::venue(career) : world.neutralVenue
        ? "Sede neutral no registrada"
        : club_management::stadiumName(career,home);

    club_management::record(career,home,away,result,world);
    career.worldMatchHistory.push_back(world);

    if (!career.myTeam) return;
    const bool myHome = (&home == career.myTeam);
    const bool myAway = (&away == career.myTeam);
    if (!myHome && !myAway) return;

    const int myGoals = myHome ? result.homeGoals : result.awayGoals;
    const int oppGoals = myHome ? result.awayGoals : result.homeGoals;
    const int myShots = myHome ? result.homeShots : result.awayShots;
    const int oppShots = myHome ? result.awayShots : result.homeShots;
    const int myPoss = myHome ? result.homePossession : result.awayPossession;
    const int oppPoss = myHome ? result.awayPossession : result.homePossession;
    const int mySubs = myHome ? result.homeSubstitutions : result.awaySubstitutions;
    const int oppSubs = myHome ? result.awaySubstitutions : result.homeSubstitutions;
    const int myCorners = myHome ? result.homeCorners : result.awayCorners;
    const int oppCorners = myHome ? result.awayCorners : result.homeCorners;
    const string opponent = myHome ? away.name : home.name;
    const Team& myTeam = myHome ? home : away;
    const Team& oppTeam = myHome ? away : home;

    if (result.weather == "No disputado") {
        career.lastMatchAnalysis =
            competition + ": " +
            career.myTeam->name + " " +
            to_string(myGoals) + "-" +
            to_string(oppGoals) + " " +
            opponent +
            " | Resultado administrativo: " +
            result.verdict;

        if (!result.report.explanation.likelyReason.empty()) {
            career.lastMatchAnalysis +=
                " | Motivo: " +
                result.report.explanation.likelyReason;
        }

        career.lastMatchReportLines = result.reportLines;
        career.lastMatchEvents = result.events;
        career.lastMatchPlayerOfTheMatch.clear();

        match_center_service::captureLastMatchCenter(
            career, home, away, result, cupMatch
        );

        return;
    }

    string verdict = (myGoals > oppGoals) ? "Partido controlado"
                     : (myGoals < oppGoals) ? "Derrota con ajustes pendientes"
                                            : "Empate cerrado";
    string recommendation = "Mantener base y ajustar rotacion segun forma individual";
    string reason = (myTeam.matchInstruction == "Juego directo" && oppTeam.defensiveLine >= 4)
                        ? "se encontro espacio a la espalda"
                        : (myTeam.pressingIntensity >= 4 && oppPoss <= 46)
                              ? "la presion sostuvo recuperaciones altas"
                              : (oppTeam.pressingIntensity >= 4 && myPoss <= 45)
                                    ? "costo salir ante la presion rival"
                                    : "el partido se definio por detalles";

    if (myShots < oppShots && myPoss < 50) verdict += ", falto presencia ofensiva";
    else if (myShots > oppShots && myGoals <= oppGoals) verdict += ", falto eficacia";
    else if (myPoss >= 55 && myGoals >= oppGoals) verdict += ", buen control del ritmo";
    if (myCorners > oppCorners + 2) verdict += ", se cargo el area rival";
    if (myPoss < 45 && myGoals > oppGoals) verdict += ", transiciones muy efectivas";
    if (myShots + 2 < oppShots && myPoss < 48) {
        recommendation = "Subir un punto la altura de linea o el tempo para recuperar iniciativa";
    } else if (myGoals < oppGoals && myShots >= oppShots) {
        recommendation = "Trabajar finalizacion y pelota parada en la semana";
    } else if (myCorners + 2 < oppCorners) {
        recommendation = "Explorar 'Por bandas' o laterales mas altos para cargar el area";
    } else if (myPoss >= 55 && myGoals == 0) {
        recommendation = "Mantener posesion pero acelerar ultimo tercio con juego mas directo";
    }
    if (!result.report.explanation.likelyReason.empty()) {
        reason = result.report.explanation.likelyReason;
    }
    if (!result.report.explanation.tacticalStory.empty()) {
        recommendation = result.report.explanation.tacticalStory;
    }

    career.lastMatchAnalysis =
        competition + ": " + career.myTeam->name + " " +
        to_string(myGoals) + "-" + to_string(oppGoals) + " " + opponent +
        " | Tiros " + to_string(myShots) + "-" + to_string(oppShots) +
        " | Posesion " + to_string(myPoss) + "-" + to_string(oppPoss) +
        " | Corners " + to_string(myCorners) + "-" + to_string(oppCorners) +
        " | xG " + buildCompactXgText(myHome ? result.stats.homeExpectedGoals : result.stats.awayExpectedGoals) + "/" +
        buildCompactXgText(myHome ? result.stats.awayExpectedGoals : result.stats.homeExpectedGoals) +
        " | Cambios " + to_string(mySubs) + "-" + to_string(oppSubs) +
        " | Clima " + result.weather +
        " | " + lineMap(myTeam) +
        " | " + verdict +
        " | Clave: " + reason +
        " | Recomendacion: " + recommendation +
        (result.report.explanation.fatigueStory.empty() ? "" : " | Fatiga: " + result.report.explanation.fatigueStory) +
        (result.report.playerOfTheMatch.empty() ? "" : " | Figura: " + result.report.playerOfTheMatch) +
        (result.report.postMatchImpact.empty() ? "" : " | Post: " + result.report.postMatchImpact);

    career.lastMatchReportLines = result.reportLines;
    career.lastMatchEvents = result.events;
    career.lastMatchPlayerOfTheMatch = result.report.playerOfTheMatch;
    match_center_service::captureLastMatchCenter(career, home, away, result, cupMatch);
}

string buildLastMatchInsightText(const Career& career,
                                 size_t maxReportLines,
                                 size_t maxEvents) {
    if (career.lastMatchAnalysis.empty() && career.lastMatchReportLines.empty() && career.lastMatchEvents.empty()) {
        return "No hay ultimo analisis de partido.";
    }

    ostringstream out;
    out << match_center_service::formatLastMatchCenter(career, min(maxReportLines, static_cast<size_t>(4)), maxEvents) << "\r\n";
    if (!career.lastMatchAnalysis.empty()) {
        out << "\r\nMatchReport\r\n";
        const size_t count = min(maxReportLines, career.lastMatchReportLines.size());
        for (size_t i = 0; i < count; ++i) {
            out << "- " << career.lastMatchReportLines[i] << "\r\n";
        }
    }
    appendSection(out, "\r\nMatchTimeline", career.lastMatchEvents, maxEvents);
    return out.str();
}

}  // namespace career_match_analysis
