#include <limits>
#include "gui/gui_view_builders.h"

#ifdef _WIN32

#include "career/career_support.h"
#include "career/club_management.h"
#include "ai/team_ai.h"
#include "career/league_fixture_dates.h"
#include "career/season_cup.h"
#include "utils/utils.h"

#include <algorithm>
#include <sstream>

namespace {

struct CalendarPreview {
    const Team* opponent = nullptr;
    std::string venue = "-";
    std::string stadium;
    std::string date;
    bool friendly = false;
    int fixtureDensity = 0;
    int heavyLegs = 0;
    int risk = 0;
    std::string riskReason;
    std::string focus;
    std::string focusReason;
};

int countUpcomingManagedFixtures(const Career& career, int lookaheadWeeks) {
    if (!career.myTeam || career.currentWeek < 1) return 0;
    int fixtures = 0;
    if (footballito_calendar::isPreseason(career)) {
        const int monday = career.currentDate.day - footballito_calendar::dayOfWeek(career.currentDate) + 1;
        for (const auto& m:domestic::upcoming(career,*career.myTeam))
            if (m.january && m.january<monday+7*lookaheadWeeks) ++fixtures;
        const auto days=footballito_calendar::friendlySchedule(career);
        for (size_t i = 0; i < days.size(); ++i) {
            const int day = days[i];
            if (day < career.currentDate.day || day >= monday + 7 * lookaheadWeeks) continue;
            const int number = static_cast<int>(i + 1);
            for (const auto& match : footballito_calendar::friendlyRound(career, number)) {
                const Team* home = career.getActiveTeamAt(match.first);
                const Team* away = career.getActiveTeamAt(match.second);
                if (home && away && (home == career.myTeam || away == career.myTeam) &&
                    !footballito_calendar::friendlyResult(career, number, *home, *away)) ++fixtures;
            }
        }
        lookaheadWeeks -= (footballito_calendar::leagueStart.day - monday) / 7;
    }
    const int finalWeek = std::min(static_cast<int>(career.schedule.size()), career.currentWeek + lookaheadWeeks - 1);
    if (season_cup::inRound(career,career.myTeam) && season_cup::nextWeek(career)<=finalWeek) ++fixtures;
    for (const auto& m:domestic::upcoming(career,*career.myTeam))
        if (m.week && m.week<=finalWeek) ++fixtures;
    for (int week = career.currentWeek; week <= finalWeek; ++week) {
        for (const auto& match : career.schedule[static_cast<size_t>(week - 1)]) {
            const Team* home = career.getActiveTeamAt(match.first);
            const Team* away = career.getActiveTeamAt(match.second);
            if (!home || !away || (home != career.myTeam && away != career.myTeam)) continue;
            if (week == career.currentWeek && (career.leagueMatchesPlayedThisWeek ||
                footballito_calendar::leagueResult(career,week,*home,*away))) continue;
            ++fixtures;
        }
    }
    return fixtures;
}

CalendarPreview buildCalendarPreview(const Career& career) {
    CalendarPreview preview;
    if (!career.myTeam || career.currentWeek < 1 ||
        career.currentWeek > static_cast<int>(career.schedule.size())) {
        preview.riskReason = "Sin fecha activa";
        preview.focus = "Planificar cierre";
        preview.focusReason = "No hay rival de liga inmediato.";
        return preview;
    }

    const auto fixture = footballito_calendar::nextManagedFixture(career);
    preview.date = footballito_calendar::fixtureDateLabel(career, fixture);
    preview.friendly = fixture.friendlyDay != 0;
    preview.opponent = fixture.opponent;
    if (preview.opponent) {
        preview.venue = fixture.neutral ? "Neutral" : fixture.home ? "Local" : "Visita";
        if (fixture.neutral) {
            preview.stadium = "Sede neutral";
        } else {
            const Team* host = fixture.home ? career.myTeam : preview.opponent;
            if (host) preview.stadium = club_management::stadiumName(career, *host);
        }
    }

    preview.fixtureDensity = countUpcomingManagedFixtures(career, 4);
    preview.heavyLegs = static_cast<int>(std::count_if(career.myTeam->players.begin(), career.myTeam->players.end(), [](const Player& player) {
        return player.fitness < 62 || player.fatigueLoad >= 60 || player.injured;
    }));

    if (!preview.opponent) {
        preview.riskReason = "Tu club no aparece en la fecha actual";
        preview.focus = "Recuperacion";
        preview.focusReason = "Semana libre para bajar carga y ajustar roles.";
        return preview;
    }

    const Team& team = *career.myTeam;
    const Team& opponent = *preview.opponent;
    const bool derby = areRivalClubs(team, opponent);
    int risk = 18;
    risk += std::max(0, opponent.getAverageSkill() - team.getAverageSkill()) * 2;
    risk += std::max(0, opponent.morale - team.morale) / 2;
    risk += preview.venue == "Visita" ? 8 : 0;
    risk += derby ? 15 : 0;
    risk += std::max(0, preview.fixtureDensity - 2) * 6;
    risk += preview.heavyLegs * 3;
    risk += career.boardWarningWeeks > 0 ? 6 : 0;
    preview.risk = clampInt(risk, 0, 100);

    if (derby) {
        preview.riskReason = "Clasico: sube presion emocional y disciplina.";
    } else if (opponent.getAverageSkill() > team.getAverageSkill() + 4) {
        preview.riskReason = "Rival superior en media de plantel.";
    } else if (preview.heavyLegs >= 4) {
        preview.riskReason = "El XI llega con carga fisica acumulada.";
    } else if (preview.venue == "Visita") {
        preview.riskReason = "Salida de visita con menor margen de control.";
    } else {
        preview.riskReason = "Riesgo competitivo normal para la fecha.";
    }

    if (preview.heavyLegs >= 4 || preview.fixtureDensity >= 3) {
        preview.focus = "Recuperacion";
        preview.focusReason = "Bajar carga antes de sostener intensidad.";
    } else if (opponent.getTotalAttack() > team.getTotalDefense() + 25) {
        preview.focus = "Defensa";
        preview.focusReason = "Proteger area y reducir volumen rival.";
    } else if (opponent.defensiveLine <= 2 || opponent.width <= 2) {
        preview.focus = "Ataque por bandas";
        preview.focusReason = "Abrir un bloque que defiende bajo o estrecho.";
    } else if (opponent.pressingIntensity >= 4 || opponent.tempo >= 4) {
        preview.focus = "Salida limpia";
        preview.focusReason = "Superar presion y pausar transiciones.";
    } else if (team.getTotalAttack() < opponent.getTotalDefense()) {
        preview.focus = "Balon parado";
        preview.focusReason = "Buscar ventajas cuando el rival defiende mejor.";
    } else {
        preview.focus = "Preparacion partido";
        preview.focusReason = "Mantener plan base y ajustar por rival.";
    }
    return preview;
}

std::string calendarRiskLabel(int risk) {
    if (risk >= 72) return "Alto";
    if (risk >= 50) return "Medio";
    if (risk >= 30) return "Controlado";
    return "Bajo";
}

std::string calendarRoundSummary(const Career& career) {
    if (career.currentWeek < 1 || career.currentWeek > static_cast<int>(career.schedule.size())) {
        return "Sin jornada activa.";
    }
    const auto& round = career.schedule[static_cast<size_t>(career.currentWeek - 1)];
    const int today = footballito_calendar::dayOfWeek(career.currentDate);
    size_t played = 0, pendingToday = 0;
    const WorldMatchRecord* clubResult = nullptr;
    for (size_t i = 0; i < round.size(); ++i) {
        const auto* home = career.getActiveTeamAt(round[i].first);
        const auto* away = career.getActiveTeamAt(round[i].second);
        if (!home || !away) continue;
        const auto* result = footballito_calendar::leagueResult(career, career.currentWeek, *home, *away);
        if (result || career.leagueMatchesPlayedThisWeek) {
            ++played;
            if (home == career.myTeam || away == career.myTeam) clubResult = result;
        } else if (footballito_calendar::pendingWeekday(career, career.currentWeek, i) == today) {
            ++pendingToday;
        }
    }
    std::ostringstream out;
    out << "Jornada " << career.currentWeek << "  |  " << footballito_calendar::leagueDateLabel(career.currentDate)
        << "\r\n" << played << " de " << round.size() << " partidos disputados"
        << "  |  Pendientes hoy: " << pendingToday;
    if (clubResult) {
        out << "\r\n" << clubResult->homeTeam << " " << clubResult->homeGoals
            << " - " << clubResult->awayGoals << " " << clubResult->awayTeam;
    }
    out << "\r\n\r\nPróximo partido de tu club\r\n" << gui_win32::findNextMatchLine(career);
    return out.str();
}

std::string calendarPreviewSummary(const Career& career, const CalendarPreview& preview, int fixtureLimit) {
    std::ostringstream out;
    out << gui_win32::findNextMatchLine(career) << "\r\n";
    const auto next=footballito_calendar::nextManagedFixture(career);
    if (next.cup && !next.superDay) {
        const auto league=footballito_calendar::nextLeagueOrFriendly(career);
        if (league.opponent && league.week==next.week) {
            const int kickoff=footballito_calendar::kickoff(career.currentSeason,league.week,
                league.home ? career.myTeam->name : league.opponent->name);
            const int gap=(league.weekday-next.weekday)*1440+kickoff-footballito_calendar::cupKickoff;
            out << "Liga · " << footballito_calendar::fixtureDateLabel(career,league)
                << " (" << gap/60 << " h" << (gap%60 ? " 30 min" : "") << " de descanso)\r\n";
        }
    }
    out << "Partidos visibles: ";
    if (career.currentWeek >= 1) {
        out << std::min(fixtureLimit, countUpcomingManagedFixtures(career, static_cast<int>(career.schedule.size())));
    } else {
        out << 0;
    }
    if (preview.opponent) {
        out << "\r\nPrevia: " << preview.venue << " vs " << preview.opponent->name
            << " | Estadio: " << (preview.stadium.empty() ? "No registrado" : preview.stadium)
            << " | Riesgo " << calendarRiskLabel(preview.risk) << " " << preview.risk << "/100"
            << " | Foco sugerido: " << preview.focus;
        out << "\r\nRival media " << preview.opponent->getAverageSkill()
            << " | moral " << preview.opponent->morale
            << " | formacion " << preview.opponent->formation
            << " | proximas 4 sem " << preview.fixtureDensity << " partido(s)";
    } else {
        out << "\r\nPrevia: sin rival inmediato | Foco sugerido: " << preview.focus;
    }
    return out.str();
}

}  // namespace

namespace gui_win32 {

OpponentPreview buildOpponentPreview(const Career& career) {
    OpponentPreview result;
    if (!career.myTeam) return result;
    const auto match = buildCalendarPreview(career);
    result.plan = matchPreparationFor(match.opponent);
    result.currentInstruction = career.myTeam->matchInstruction;
    result.currentTraining = career.myTeam->trainingFocus;
    result.energy = career.managerStress.energy;
    result.heavyLegs = match.heavyLegs;
    if (!match.opponent) return result;

    Team rival = *match.opponent;
    if (!career.isHumanControlledTeam(rival))
        rival.formation = team_ai::chooseFormation(rival,career.myTeam);
    result.name = rival.name;
    result.venue = match.venue;
    result.date = match.date;
    result.formation = rival.formation;
    result.mentality = tacticMentalityLabel(rival);
    result.pressing = rival.pressingIntensity;
    result.defensiveLine = rival.defensiveLine;
    result.width = rival.width;
    result.risk = match.risk;
    result.riskLabel = calendarRiskLabel(match.risk);
    result.lineups = compareLineups(career);

    // El once probable puede estar incompleto. No atribuir medias a líneas vacías.
    std::array<int, 3> totals{}, counts{};
    int best = -1;
    for (int index : rival.getStartingXIIndices()) {
        const auto& player = rival.players[index];
        if (player.injured || player.matchesSuspended > 0) continue;
        const auto pos = normalizePosition(player.position);
        const int line = pos == "DEF" ? 0 : pos == "MED" ? 1 : pos == "DEL" ? 2 : -1;
        if (line < 0) continue;
        totals[line] += player.skill;
        ++counts[line];
        const int score = player.skill * 3 + player.currentForm;
        if (score > best) {
            best = score;
            result.keyPlayer = player.name;
            result.keyPosition = pos;
            result.keySkill = player.skill;
        }
    }
    for (size_t i = 0; i < counts.size(); ++i) {
        if (counts[i]) result.strengths[i] = (totals[i] + counts[i] / 2) / counts[i];
    }
    return result;
}

GuiPageModel buildCalendarModel(AppState& state) {
    GuiPageModel model;
    std::vector<std::string> alerts = buildAlertLines(state.career);
    model.title = pageTitleFor(state.currentPage);
    model.breadcrumb = breadcrumbFor(state.currentPage);
    model.metrics = buildMetrics(state, alerts);
    model.infoLine = "Calendario competitivo con proximos partidos, copa y contexto de temporada.";
    model.summary.title = "CalendarSummary";
    const bool currentRound = state.currentFilter == "Esta jornada";
    const bool preseason = footballito_calendar::isPreseason(state.career);
    if (currentRound) model.infoLine = "Resultados y partidos pendientes de tu división, ordenados por día.";
    if (preseason) model.infoLine = "Pretemporada de enero. La liga comienza el viernes 30.";
    const int fixtureLimit =
        currentRound || state.currentFilter == "Toda la fase"
            ? std::numeric_limits<int>::max()
            : (state.currentFilter == "Proximos 10" ? 10 : 5);
    model.primary = buildFixtureModel(state.career, fixtureLimit, currentRound);
    model.secondary.title = "CupAndSeasonNotes";
    model.secondary.columns = {{L"Item", 180}, {L"Estado", 280}, {L"Contexto", 180}};
    model.footer.title = "SeasonHistory";
    model.footer.columns = {{L"Temp", 60}, {L"Club", 170}, {L"Puesto", 60}, {L"Campeon", 180}, {L"Nota", 280}};
    model.detail.title = "SeasonFlowController";
    model.feed.title = "NewsFeedPanel";
    model.feed.lines = buildFeedLines(state.career, "");

    if (!state.career.myTeam) {
        const Career& career = state.career;
        const int profileIndex = career.activeHumanManagerIndex;

        const bool unemployedCareer =
            profileIndex >= 0 &&
            profileIndex < static_cast<int>(career.humanManagers.size()) &&
            career.humanManagers[static_cast<size_t>(profileIndex)].teamName.empty() &&
            career.getActiveTeamCount() > 0 &&
            !career.schedule.empty();

        if (unemployedCareer) {
            model.infoLine =
                "Carrera activa | Entrenador sin club | Calendario de la division";

            model.summary.content =
                "ENTRENADOR SIN CLUB\r\n"
                "Temporada: " + std::to_string(career.currentSeason) +
                " | Jornada: " + std::to_string(career.currentWeek) +
                "\r\nDivision: " + divisionDisplay(career.activeDivision) +
                "\r\nPuedes consultar los partidos sin dirigir ningun equipo.";

            model.secondary.title = "Situacion competitiva";
            model.secondary.columns = {
                {L"Area", 150},
                {L"Estado", 220},
                {L"Contexto", 240}
            };

            model.secondary.rows.push_back({
                "Entrenador",
                "Sin club",
                "No tienes partido propio"
            });

            model.secondary.rows.push_back({
                "Division",
                divisionDisplay(career.activeDivision),
                "Calendario de la competicion"
            });

            model.secondary.rows.push_back({
                "Jornada",
                std::to_string(career.currentWeek),
                "La competicion sigue avanzando"
            });

            for (auto it = career.history.rbegin();
                 it != career.history.rend() &&
                 model.footer.rows.size() < 6;
                 ++it) {
                model.footer.rows.push_back({
                    std::to_string(it->season),
                    it->club,
                    std::to_string(it->finish),
                    it->champion,
                    it->note
                });
            }

            if (model.footer.rows.empty()) {
                model.footer.rows.push_back({
                    "-", "-", "-", "-", "Sin historial"
                });
            }

            model.detail.content =
                "CALENDARIO INFORMATIVO\r\n\r\n"
                "Los encuentros pertenecen a la division activa.\r\n"
                "Actualmente no diriges ninguno de esos clubes.\r\n"
                "Puedes seguir avanzando dias y consultar ofertas "
                "laborales en Directiva.\r\n\r\n"
                "Filtro actual: " + state.currentFilter;

            return model;
        }

        model.summary.content = "No hay calendario cargado.";
        model.detail.content = "Inicia una carrera.";
        return model;
    }

    const CalendarPreview preview = buildCalendarPreview(state.career);
    if (preseason) {
        std::ostringstream summary;
        summary << "Pretemporada  |  " << footballito_calendar::leagueDateLabel(state.career.currentDate)
                << (state.career.currentDate.day == 29 ? "  |  Falta " : "  |  Faltan ") << footballito_calendar::leagueStart.day - state.career.currentDate.day
                << (state.career.currentDate.day == 29 ? " día" : " días") << " para la liga"
                << "\r\n" << findNextMatchLine(state.career)
                << "\r\n\r\nPlan semanal: " << state.career.myTeam->trainingFocus
                << "\r\nPrepara el once en Tácticas y prueba juveniles de Cantera."
                << "\r\n" << (currentRound ? "Los amistosos no suman puntos ni tarjetas de liga."
                                           : "Elige Esta jornada para ver los resultados de los amistosos.");
        model.summary.content = summary.str();
    } else {
        model.summary.content = currentRound
            ? calendarRoundSummary(state.career)
            : calendarPreviewSummary(state.career, preview, fixtureLimit) + "\r\nFiltro calendario: " + state.currentFilter;
    }
    // FOOTBALLITO_CALENDAR_TITLE_287
    // Titulo legible para la preparacion del proximo partido.
    model.secondary.title = "Preparación del partido";
    model.secondary.columns = {{L"Area", 150}, {L"Lectura", 240}, {L"Accion", 260}};
    model.secondary.rows.push_back({"Division activa", divisionDisplay(state.career.activeDivision),
                                    preseason ? "Pretemporada" : "Sem " + std::to_string(state.career.currentWeek)});
    if (preview.opponent) {
        model.secondary.rows.push_back({"Proximo rival",
                                        preview.venue + " · " +
                                            (preview.stadium.empty() ? "Estadio no registrado" : preview.stadium) +
                                            " vs " + preview.opponent->name,
                                        "Media " + std::to_string(preview.opponent->getAverageSkill()) +
                                            " | moral " + std::to_string(preview.opponent->morale)});
        model.secondary.rows.push_back({"Riesgo de fecha",
                                        calendarRiskLabel(preview.risk) + " " + std::to_string(preview.risk) + "/100",
                                        preview.riskReason});
        model.secondary.rows.push_back({"Foco semanal", preview.focus, preview.focusReason});
        model.secondary.rows.push_back({"Carga calendario",
                                        std::to_string(preview.fixtureDensity) + " partido(s) en 4 semanas",
                                        preview.heavyLegs >= 4 ? "Rotar y bajar intensidad" : "Carga manejable"});
    } else {
        model.secondary.rows.push_back({"Proximo rival", "Sin partido inmediato", preview.focusReason});
    }
    if (!preseason && preview.opponent) {
        const auto next=footballito_calendar::nextManagedFixture(state.career);
        const int time=next.cup ? footballito_calendar::cupKickoff :
            footballito_calendar::kickoff(state.career.currentSeason,next.week,
                next.home ? state.career.myTeam->name : next.opponent->name);
        const int days=7*(next.week-state.career.currentWeek)+next.weekday-
            footballito_calendar::dayOfWeek(state.career.currentDate);
        const int minutes=days*1440+footballito_calendar::elapsedMinutes(state.career,*state.career.myTeam,time);
        if (minutes>=0 && minutes<30*1440) {
            const int hours=minutes/60;
            const int remainder=minutes%60;
            std::string rest=std::to_string(hours)+" h";
            if (remainder) rest+=" "+std::to_string(remainder)+" min";
            model.secondary.rows.push_back({"Descanso",rest+" entre partidos",minutes<=4*1440 ?
                "Revisar rotaciones" : "Horario protegido"});
        }
    }
    const auto cupStatus=season_cup::status(state.career);
    model.summary.content+="\r\n"+season_cup::label(state.career)+" · "+cupStatus;
    model.secondary.rows.push_back({season_cup::label(state.career),cupStatus,"Ver Copas"});
    if (state.career.cups.national)
        model.secondary.rows.push_back({"Supercopa de Chile",season_cup::superStatus(state.career),"Ver Copas"});
    if (preseason) model.secondary.rows.push_back({"Inicio de liga", footballito_calendar::leagueDateLabel(footballito_calendar::leagueDateAnchor(state.career)), "Jornada 1"});
    else model.secondary.rows.push_back({"Transicion", state.career.currentWeek > static_cast<int>(state.career.schedule.size()) ? "Cierre de temporada" : "Fase regular", "SeasonService"});

    for (auto it = state.career.history.rbegin(); it != state.career.history.rend() && model.footer.rows.size() < 6; ++it) {
        model.footer.rows.push_back({
            std::to_string(it->season), it->club, std::to_string(it->finish), it->champion, it->note
        });
    }
    if (model.footer.rows.empty()) model.footer.rows.push_back({"-", "-", "-", "-", "Sin historial"});
    std::ostringstream detail;
    detail << "Previa del partido\r\n";
    if (preview.opponent) {
        detail << "- Rival: " << preview.opponent->name << " | " << preview.venue
               << " | Estadio: " << (preview.stadium.empty() ? "No registrado" : preview.stadium)
               << " | " << (preview.friendly ? "Amistoso" : preview.venue=="Neutral" ? season_cup::label(state.career) : "Liga") << " | " << preview.date << "\r\n";
        detail << "- Riesgo: " << calendarRiskLabel(preview.risk) << " "
               << preview.risk << "/100 | " << preview.riskReason << "\r\n";
        detail << "- Foco sugerido: " << preview.focus << " | " << preview.focusReason << "\r\n";
        detail << "- Carga: " << preview.fixtureDensity << " partido(s) en 4 semanas"
               << " | jugadores cargados " << preview.heavyLegs << "\r\n\r\n";
        detail << "Informe rival\r\n" << buildOpponentReport(state.career) << "\r\n\r\n";
        const auto plan = buildNextOpponentPlanLines(state.career, 5);
        if (!plan.empty()) {
            detail << "Checklist previo\r\n";
            for (const std::string& line : plan) detail << "- " << line << "\r\n";
            detail << "\r\n";
        }
    } else {
        detail << "- Sin rival inmediato. Usa la semana para recuperar fisico y ordenar objetivos.\r\n\r\n";
    }
    detail << "Microciclo\r\n" << trainingSchedulePreview(*state.career.myTeam, isCongestedWeek(state.career), 6) << "\r\n\r\n";
    detail << "El flujo semanal sincroniza calendario, finanzas, desarrollo y copa.\r\n";
    detail << "Filtro actual: " << state.currentFilter;
    model.detail.content = detail.str();
    return model;
}

GuiPageModel buildLeagueModel(AppState& state) {
    GuiPageModel model;
    std::vector<std::string> alerts = buildAlertLines(state.career);
    model.title = pageTitleFor(state.currentPage);
    model.breadcrumb = breadcrumbFor(state.currentPage);
    model.metrics = buildMetrics(state, alerts);
    model.infoLine = "Pulsa Copas para sortear cruces, revisar resultados y ver la premiación.";
    model.summary.title = "CompetitionSummary";
    model.primary = buildLeagueTableModel(state.career, state.currentFilter);
    model.secondary.title = "RaceContext";
    model.secondary.columns = {{L"Zona", 110}, {L"Club", 180}, {L"Pts", 60}, {L"Dato", 200}};
    model.footer.title = "SeasonRecords";
    model.footer.columns = {{L"Temp", 60}, {L"Club", 170}, {L"Puesto", 60}, {L"Ascenso/Descenso", 240}, {L"Nota", 200}};
    model.detail.title = "CompetitionReport";
    model.feed.title = "NewsFeedPanel";
    model.feed.lines = buildFeedLines(state.career, state.currentFilter == "Grupo actual" ? "" : "Resultados");

    model.summary.content = buildCompetitionSummaryService(state.career);
    model.detail.content = season_cup::label(state.career)+" · "+season_cup::status(state.career)+
        "\r\nSupercopa de Chile · "+season_cup::superStatus(state.career)+"\r\n\r\n"+model.summary.content;

    if (state.career.myTeam && !model.primary.rows.empty()) {
        model.secondary.rows.push_back({"Tu club", state.career.myTeam->name, std::to_string(state.career.myTeam->points),
                                        "Puesto " + std::to_string(state.career.currentCompetitiveRank())});
        LeagueTable table = selectedLeagueTable(state);
        Team* leader = table.teams.empty() ? nullptr : table.teams.front();
        const int relegationSlots = state.career.activeDivision == "primera division" ? 2 : 1;
        if (leader) {
            model.secondary.rows.push_back({"Lider", leader->name, std::to_string(leader->points),
                                            "Media " + std::to_string(leader->getAverageSkill())});
        }
        if (state.career.cups.national) {
            const auto& winner = state.career.cupChampion;
            if (!winner.empty())
                model.secondary.rows.push_back({"Supercopa", winner, "-", "Campeón de Copa Chile"});
            const auto& leagueCup=state.career.cups.league.champion;
            if (!leagueCup.empty()) model.secondary.rows.push_back({"Supercopa",leagueCup,"-","Campeón de Copa de la Liga"});
            if (state.career.activeDivision == "primera division" && leader && table.teams.size() >= 2 &&
                leader->wins + leader->losses + leader->draws > 0) {
                for (int i=0;i<2;++i)
                    model.secondary.rows.push_back({"Supercopa",table.teams[i]->name,std::to_string(table.teams[i]->points),
                        std::to_string(i+1)+"º provisional de liga"});
            }
        }
        const int visibleRelegationSlots =
            std::min(relegationSlots, static_cast<int>(table.teams.size()));
        for (int i = visibleRelegationSlots; i > 0; --i) {
            const size_t index = table.teams.size() - static_cast<size_t>(i);
            Team* relegationTeam = table.teams[index];
            if (!relegationTeam) continue;

            model.secondary.rows.push_back({
                "Descenso",
                relegationTeam->name,
                std::to_string(relegationTeam->points),
                "Puesto " + std::to_string(index + 1) +
                    " | Moral " + std::to_string(relegationTeam->morale)
            });
        }
    }
    for (auto it = state.career.history.rbegin(); it != state.career.history.rend() && model.footer.rows.size() < 6; ++it) {
        model.footer.rows.push_back({
            std::to_string(it->season), it->club, std::to_string(it->finish),
            it->promoted + " / " + it->relegated, it->note
        });
    }
    return model;
}

}  // namespace gui_win32

#endif




