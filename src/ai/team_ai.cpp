#include "career/career_runtime.h"
#include "ai/team_ai.h"

#include "engine/team_personality.h"
#include "engine/formations.h"
#include "simulation/match_engine_internal.h"
#include "utils/utils.h"
#include "core/football_constants.h"

#include <algorithm>
#include <array>
#include <map>

using namespace std;

namespace {

constexpr int LOW_FITNESS_TACTICS = 60;
constexpr int LOW_MORALE_TACTICS = 35;
constexpr int GOOD_FITNESS = 68;
constexpr int EXCELLENT_FITNESS = 72;
constexpr int HIGH_PROFILE_BIAS = 72;
constexpr int VERY_HIGH_PROFILE_BIAS = 74;
constexpr int STRONG_BLOCK_BIAS = 76;
constexpr int MIN_TACTICAL_CHANGE_INTERVAL = 10;

int averageAvailableFitness(const Team& team) {
    int total = 0;
    int count = 0;
    for (const auto& player : team.players) {
        if (player.injured || player.matchesSuspended > 0) continue;
        total += player.fitness;
        count++;
    }
    return count > 0 ? total / count : 50;
}

int unavailableCount(const Team& team) {
    int unavailable = 0;
    for (const auto& player : team.players) {
        if (player.injured || player.matchesSuspended > 0) unavailable++;
    }
    return unavailable;
}

bool hasDirectThreat(const Team& team) {
    for (const auto& player : team.players) {
        if (normalizePosition(player.position) != "DEL") continue;
        if (playerHasTrait(player, "Competidor") || match_internal::compactToken(player.role) == "poacher" ||
            match_internal::compactToken(player.role) == "objetivo") {
            return true;
        }
    }
    return false;
}

bool applySetting(int& value, int target, int lo, int hi) {
    int clamped = clampInt(target, lo, hi);
    if (value == clamped) return false;
    value = clamped;
    return true;
}

bool applySetting(string& value, const string& target) {
    if (value == target) return false;
    value = target;
    return true;
}


bool evaluateScoreSituation(Team& team,
                            const Team& opponent,
                            const TeamPersonalityProfile& profile,
                            int minute,
                            int scoreDiff,
                            int avgFitness,
                            bool strategicAdjustmentAllowed,
                            string& note) {
    if (!strategicAdjustmentAllowed) return false;

    bool changed = false;

    if (scoreDiff <= -2 && minute >= 55) {
        if (profile.transitionBias >= profile.pressBias &&
            profile.transitionBias >= HIGH_PROFILE_BIAS) {
            changed |= applySetting(team.tactics, "Counter");
            changed |= applySetting(team.matchInstruction, "Juego directo");
            changed |= applySetting(team.tempo, team.tempo + 2, 1, 5);
            changed |= applySetting(team.width, 4, 1, 5);
            note = team.name + " acelera un plan vertical para remontar";
        } else {
            changed |= applySetting(
                team.tactics,
                profile.pressBias >= HIGH_PROFILE_BIAS ? "Pressing" : "Offensive");
            changed |= applySetting(team.matchInstruction, "Presion final");
            changed |= applySetting(team.pressingIntensity, team.pressingIntensity + 1, 1, 5);
            changed |= applySetting(team.defensiveLine, team.defensiveLine + 1, 1, 5);
            changed |= applySetting(team.tempo, team.tempo + 1, 1, 5);
            changed |= applySetting(team.width, 4, 1, 5);
            note = team.name + " cambia a un plan de urgencia para remontar";
        }
    } else if (scoreDiff == -1 && minute >= 65) {
        if (profile.transitionBias >= HIGH_PROFILE_BIAS &&
            opponent.defensiveLine >= 4) {
            changed |= applySetting(team.tactics, "Counter");
            changed |= applySetting(team.matchInstruction, "Juego directo");
            changed |= applySetting(team.tempo, team.tempo + 1, 1, 5);
            changed |= applySetting(team.width, 4, 1, 5);
            note = team.name + " busca la espalda de la ultima linea rival";
        } else if (profile.widthBias >= HIGH_PROFILE_BIAS) {
            changed |= applySetting(team.tactics, "Offensive");
            changed |= applySetting(team.matchInstruction, "Por bandas");
            changed |= applySetting(team.width, 5, 1, 5);
            changed |= applySetting(team.tempo, team.tempo + 1, 1, 5);
            note = team.name + " carga amplitud y centros para romper el partido";
        } else {
            changed |= applySetting(
                team.tactics,
                opponent.tactics == "Defensive" ? "Offensive" : "Pressing");
            changed |= applySetting(
                team.matchInstruction,
                opponent.defensiveLine >= 4 ? "Juego directo" : "Por bandas");
            changed |= applySetting(team.pressingIntensity, team.pressingIntensity + 1, 1, 5);
            changed |= applySetting(team.tempo, team.tempo + 1, 1, 5);
            changed |= applySetting(team.defensiveLine, team.defensiveLine + 1, 1, 5);
            note = team.name + " adelanta lineas y asume mas riesgo";
        }
    } else if (scoreDiff >= 1 &&
               minute >= (profile.blockBias >= HIGH_PROFILE_BIAS ? 68 : 75)) {
        changed |= applySetting(team.tactics, "Defensive");
        changed |= applySetting(
            team.matchInstruction,
            avgFitness < LOW_FITNESS_TACTICS ? "Pausar juego" : "Bloque bajo");
        changed |= applySetting(team.pressingIntensity, team.pressingIntensity - 1, 1, 5);
        changed |= applySetting(team.tempo, team.tempo - 1, 1, 5);
        changed |= applySetting(team.defensiveLine, team.defensiveLine - 1, 1, 5);
        note = profile.blockBias >= HIGH_PROFILE_BIAS
                   ? team.name + " protege la ventaja antes de tiempo con su sello conservador"
                   : team.name + " protege la ventaja con un bloque mas conservador";
    } else if (scoreDiff == 0 &&
               minute >= 70 &&
               team.getAverageSkill() >= opponent.getAverageSkill() + 4) {
        changed |= applySetting(
            team.matchInstruction,
            profile.transitionBias >= HIGH_PROFILE_BIAS ? "Juego directo" : "Por bandas");
        changed |= applySetting(team.tempo, team.tempo + 1, 1, 5);
        changed |= applySetting(
            team.width,
            profile.widthBias >= HIGH_PROFILE_BIAS ? 5 : 4,
            1,
            5);
        if (profile.pressBias >= HIGH_PROFILE_BIAS && avgFitness >= 62) {
            changed |= applySetting(team.tactics, "Pressing");
        }
        note = team.name + " busca romper el empate con un plan alineado a su identidad";
    }

    return changed;
}


bool evaluateFitnessSituation(Team& team,
                              int minute,
                              int scoreDiff,
                              int avgFitness,
                              string& note) {
    bool changed = false;

    if (avgFitness < 54 && minute >= 65) {
        changed |= applySetting(team.pressingIntensity, team.pressingIntensity - 1, 1, 5);
        changed |= applySetting(team.tempo, team.tempo - 1, 1, 5);
        changed |= applySetting(team.width, max(2, team.width - 1), 1, 5);
        if (changed && note.empty())
            note = team.name + " baja revoluciones por desgaste";
    }

    if (avgFitness < 48 && minute >= 72) {
        bool survival = false;
        survival |= applySetting(team.tactics, scoreDiff >= 0 ? "Defensive" : "Counter");
        survival |= applySetting(team.matchInstruction, scoreDiff >= 0 ? "Pausar juego" : "Juego directo");
        survival |= applySetting(team.defensiveLine, team.defensiveLine - 1, 1, 5);
        survival |= applySetting(team.pressingIntensity, team.pressingIntensity - 1, 1, 5);
        if (survival) {
            changed = true;
            note = note.empty() ? team.name + " protege energia para el cierre"
                                : note + "; " + team.name + " administra el desgaste extremo";
        }
    }

    return changed;
}


bool evaluateNumericalAdvantage(Team& team,
                                int minute,
                                int scoreDiff,
                                int opponentAvailablePlayers,
                                bool strategicAdjustmentAllowed,
                                string& note) {
    if (!strategicAdjustmentAllowed ||
        scoreDiff != 0 ||
        minute < 60 ||
        opponentAvailablePlayers > 10)
        return false;

    bool changed=false;
    changed |= applySetting(team.tactics,"Offensive");
    changed |= applySetting(team.matchInstruction, team.width>=4 ? "Por bandas":"Juego directo");
    changed |= applySetting(team.tempo, team.tempo+1,1,5);
    changed |= applySetting(team.defensiveLine, team.defensiveLine+1,1,5);

    if(changed){
        note = note.empty() ? team.name + " acelera al detectar superioridad numerica"
                            : note + "; " + team.name + " explota el hombre de mas";
    }
    return changed;
}

bool evaluateRedCardSituation(Team& team,
                              int availablePlayers,
                              int scoreDiff,
                              string& note){
    if(availablePlayers>10) return false;
    bool changed=false;
    changed |= applySetting(team.defensiveLine, team.defensiveLine-1,1,5);
    changed |= applySetting(team.width, team.width-1,1,5);
    if(scoreDiff>=0){
        changed |= applySetting(team.tactics,"Defensive");
        changed |= applySetting(team.matchInstruction,"Bloque bajo");
        changed |= applySetting(team.pressingIntensity,team.pressingIntensity-1,1,5);
        changed |= applySetting(team.tempo,team.tempo-1,1,5);
    }else{
        changed |= applySetting(team.tactics,"Counter");
        changed |= applySetting(team.matchInstruction,"Juego directo");
    }
    if(changed){
        note = note.empty() ? team.name + " recompone su estructura tras la expulsion"
                            : note + "; " + team.name + " protege zonas tras quedarse con diez";
    }
    return changed;
}


bool evaluateOpponentFatigue(Team& team,
                             int minute,
                             int scoreDiff,
                             int avgFitness,
                             int opponentFitness,
                             bool strategicAdjustmentAllowed,
                             string& note){
    if(!strategicAdjustmentAllowed ||
       minute<65 ||
       scoreDiff!=0 ||
       opponentFitness>55 ||
       avgFitness<opponentFitness+8)
        return false;
    bool changed=false;
    changed |= applySetting(team.tactics,"Pressing");
    changed |= applySetting(team.matchInstruction,"Contra-presion");
    changed |= applySetting(team.pressingIntensity,5,1,5);
    changed |= applySetting(team.tempo,5,1,5);
    if(changed){
        note = team.name + " detecta el desgaste rival y aumenta la intensidad";
    }
    return changed;
}


bool evaluateDisciplineSituation(Team& team,
                                 int minute,
                                 int cautionedPlayers,
                                 string& note) {
    if (cautionedPlayers < 3 || minute < 45) return false;

    bool changed = false;
    changed |= applySetting(
        team.pressingIntensity,
        team.pressingIntensity - 1,
        1,
        5);
    changed |= applySetting(team.markingStyle, "Zonal");

    if (changed) {
        note = note.empty()
                   ? team.name + " baja agresividad para proteger a los amonestados"
                   : note + "; " + team.name + " reduce riesgos disciplinarios";
    }

    return changed;
}

bool evaluateFinalPush(Team& team,
                       const TeamPersonalityProfile& profile,
                       int minute,
                       int scoreDiff,
                       int avgFitness,
                       string& note) {
    if (minute < 80 || scoreDiff > -1 || avgFitness < 58) return false;

    bool changed = false;
    changed |= applySetting(
        team.tactics,
        profile.transitionBias >= VERY_HIGH_PROFILE_BIAS
            ? "Counter"
            : "Offensive");
    changed |= applySetting(
        team.matchInstruction,
        profile.transitionBias >= VERY_HIGH_PROFILE_BIAS
            ? "Juego directo"
            : "Presion final");
    changed |= applySetting(team.pressingIntensity, 5, 1, 5);
    changed |= applySetting(team.tempo, 5, 1, 5);
    changed |= applySetting(team.width, 5, 1, 5);

    if (changed) {
        note = note.empty()
                   ? team.name + " va con todo en el tramo final"
                   : note + "; " + team.name + " activa un asedio final";
    }

    return changed;
}


bool evaluateMomentumSituation(
    Team& team,
    const TeamPersonalityProfile& profile,
    int minute,
    int scoreDiff,
    int avgFitness,
    int momentumScore,
    bool strategicAdjustmentAllowed,
    string& note) {

    if (!strategicAdjustmentAllowed || minute < 30) {
        return false;
    }

    bool changed = false;

    if (momentumScore <= -55 && scoreDiff <= 0) {
        if (avgFitness >= 58 &&
            profile.pressBias >= profile.transitionBias) {

            changed |= applySetting(team.tactics, "Pressing");
            changed |= applySetting(team.matchInstruction, "Contra-presion");
            changed |= applySetting(
                team.pressingIntensity,
                team.pressingIntensity + 1,
                1,
                5);
            changed |= applySetting(
                team.defensiveLine,
                team.defensiveLine + 1,
                1,
                5);
            changed |= applySetting(
                team.tempo,
                team.tempo + 1,
                1,
                5);

            if (changed) {
                note = team.name +
                       " reacciona al dominio rival con una presion mas alta";
            }
        } else {
            changed |= applySetting(team.tactics, "Counter");
            changed |= applySetting(team.matchInstruction, "Juego directo");
            changed |= applySetting(
                team.tempo,
                team.tempo + 1,
                1,
                5);
            changed |= applySetting(
                team.width,
                team.width + 1,
                1,
                5);

            if (changed) {
                note = team.name +
                       " busca salir del asedio mediante transiciones directas";
            }
        }
    } else if (momentumScore <= -25 &&
               scoreDiff <= 0 &&
               minute >= 45) {

        changed |= applySetting(
            team.matchInstruction,
            profile.transitionBias >= HIGH_PROFILE_BIAS
                ? "Juego directo"
                : "Contra-presion");

        changed |= applySetting(
            team.pressingIntensity,
            team.pressingIntensity + 1,
            1,
            5);

        changed |= applySetting(
            team.tempo,
            team.tempo + 1,
            1,
            5);

        if (changed) {
            note = team.name +
                   " intenta recuperar la iniciativa del encuentro";
        }
    } else if (momentumScore >= 55 &&
               scoreDiff > 0 &&
               minute >= 65) {

        changed |= applySetting(
            team.tempo,
            team.tempo - 1,
            1,
            5);

        changed |= applySetting(
            team.pressingIntensity,
            team.pressingIntensity - 1,
            1,
            5);

        changed |= applySetting(
            team.matchInstruction,
            avgFitness < 58
                ? "Pausar juego"
                : "Equilibrado");

        if (changed) {
            note = team.name +
                   " administra el ritmo tras controlar el partido";
        }
    }

    return changed;
}


}  // namespace

namespace team_ai {

string chooseFormation(const Team& team, const Team* opponent) {
    // Un once guardado tiene un orden de puestos que hay que respetar.
    if (!team.preferredXI.empty() && formations::findScheme(team.formation)) return team.formation;
    array<vector<int>,3> lines;
    for (const auto& p : team.players) {
        if (p.injured || p.matchesSuspended > 0) continue;
        const auto position = normalizePosition(p.position);
        const int line = position == "DEF" ? 0 : position == "MED" ? 1 : position == "DEL" ? 2 : -1;
        if (line >= 0) lines[line].push_back(p.skill + p.fitness/6 + p.currentForm/10);
    }
    for (auto& line : lines) sort(line.begin(),line.end(),greater<int>());

    // La preferencia estable del club permite distinguir a planteles parecidos
    // sin consumir números aleatorios ni cambiar la elección al recargar.
    unsigned club = 0;
    for (unsigned char c : team.name) club = club*31u+c;
    const auto& favorite = formations::schemes[club % size(formations::schemes)];
    const auto profile = buildTeamPersonalityProfile(team);
    const auto quality = [](const Team& side) {
        int total = 0, count = 0;
        for (const auto& p : side.players) {
            if (p.injured || p.matchesSuspended > 0) continue;
            total += p.skill;
            ++count;
        }
        return count ? total/count : 0;
    };
    // Una diferencia pequeña apenas inclina la elección. Limitar el peso del
    // rival para que no se imponga a las bajas ni al estilo del entrenador.
    const int edge = opponent ? quality(team) - quality(*opponent) : 0;
    int best = -10000;
    const formations::Scheme* selected = &formations::schemes[0];
    for (const auto& scheme : formations::schemes) {
        const int count[] = {scheme.defenders,scheme.midfielders,scheme.forwards};
        int score = &scheme == &favorite ? 12 : 0;
        for (int line=0; line<3; ++line) {
            for (int i=0; i<count[line]; ++i)
                score += i < static_cast<int>(lines[line].size()) ? lines[line][i] : -50;
        }
        if (scheme.defenders == 5) {
            if (profile.coachLabel == "Orden" || profile.blockBias >= 70) score += 10;
            if (edge < 0) score += min(17, -3 * edge);
        }
        if (scheme.midfielders == 5) {
            if (profile.coachLabel == "Control" || profile.controlBias >= 70) score += 10;
            if (opponent && opponent->pressingIntensity >= 4) score += 8;
        }
        if (scheme.forwards == 3) {
            if (profile.coachLabel == "Ofensivo" || profile.widthBias >= 70) score += 8;
            if (edge > 0) score += min(15, 3 * edge);
        }
        if (scheme.midfielders == 4 && profile.coachLabel == "Intensidad") score += 5;
        if (scheme.forwards == 2 && profile.coachLabel == "Transicion") score += 5;
        if (score > best) { best = score; selected = &scheme; }
    }
    return selected->name;
}

void initializeFormations(Career& career) {
    // Las ligas de partidas anteriores arrancaban con todos los clubes en 4-4-2.
    // No rehacer un torneo que ya tenga planes propios al cargar la partida.
    map<string,bool> varied;
    for (const auto& team : career.allTeams) {
        if (!career.isHumanControlledTeam(team) && team.formation != "4-4-2" &&
            formations::findScheme(team.formation)) varied[team.division] = true;
    }
    for (auto& team : career.allTeams) {
        if (&team == career.myTeam || career.isHumanControlledTeam(team)) continue;
        if (!varied[team.division] || !formations::findScheme(team.formation))
            team.formation = chooseFormation(team);
    }
}

void prepareFormations(const Career& career, Team& home, Team& away) {
    if (&home != career.myTeam && !career.isHumanControlledTeam(home))
        home.formation = chooseFormation(home,&away);
    if (&away != career.myTeam && !career.isHumanControlledTeam(away))
        away.formation = chooseFormation(away,&home);
}

void adjustCpuTactics(Team& team, const Team& opponent, const Team* myTeam) {
    if (&team == myTeam) return;

    team.lastTacticalChangeMinute = -100;
    ensureTeamIdentity(team);
    team.formation = chooseFormation(team,&opponent);
    const TeamPersonalityProfile profile =
    buildTeamPersonalityProfile(team);

    int diff = team.getAverageSkill() - opponent.getAverageSkill();
    int avgFitness = averageAvailableFitness(team);
    int unavailable = unavailableCount(team);
    bool directThreat = hasDirectThreat(team);
    bool chaseBackSpace = opponent.defensiveLine >= 4 && directThreat;
    bool opponentAggressive = opponent.pressingIntensity >= 4 || opponent.tactics == "Pressing";

    if (avgFitness < 66 || unavailable >= 4) {
        team.rotationPolicy = std::string(Football::Rotation::Rotation);
    } else if (diff >= 6 && avgFitness >= EXCELLENT_FITNESS) {
        team.rotationPolicy = std::string(Football::Rotation::Starters);
    } else {
        team.rotationPolicy = std::string(Football::Rotation::Balanced);
    }

    if (avgFitness < LOW_FITNESS_TACTICS || team.morale <= LOW_MORALE_TACTICS) {
        team.tactics = "Defensive";
    } else if (profile.pressBias >= VERY_HIGH_PROFILE_BIAS && avgFitness >= GOOD_FITNESS && unavailable <= 3) {
        team.tactics = "Pressing";
    } else if (profile.blockBias >= STRONG_BLOCK_BIAS && (diff <= 3 || unavailable >= 3)) {
        team.tactics = "Defensive";
    } else if (profile.transitionBias >= VERY_HIGH_PROFILE_BIAS && (chaseBackSpace || opponentAggressive)) {
        team.tactics = diff >= 4 ? "Offensive" : "Counter";
    } else if (profile.widthBias >= VERY_HIGH_PROFILE_BIAS && diff >= 2 && avgFitness >= 66) {
        team.tactics = "Offensive";
    } else if (diff >= 7 && avgFitness >= 70) {
        team.tactics = "Offensive";
    } else if (opponentAggressive && chaseBackSpace) {
        team.tactics = "Counter";
    } else if (team.morale >= EXCELLENT_FITNESS && avgFitness >= EXCELLENT_FITNESS) {
        team.tactics = "Pressing";
    } else {
        team.tactics = "Balanced";
    }

    if (team.tactics == "Offensive") {
        team.pressingIntensity = 4;
        team.defensiveLine = chaseBackSpace ? 3 : 4;
        team.tempo = 4;
        team.width = 4;
        team.markingStyle = "Zonal";
    } else if (team.tactics == "Defensive") {
        team.pressingIntensity = max(1, avgFitness < 58 ? 1 : 2);
        team.defensiveLine = 2;
        team.tempo = 2;
        team.width = 3;
        team.markingStyle = opponent.width >= 4 ? "Zonal" : "Hombre";
    } else if (team.tactics == "Counter") {
        team.pressingIntensity = 3;
        team.defensiveLine = 2;
        team.tempo = 4;
        team.width = 3;
        team.markingStyle = "Zonal";
    } else if (team.tactics == "Pressing") {
        team.pressingIntensity = 4;
        team.defensiveLine = 4;
        team.tempo = 4;
        team.width = 4;
        team.markingStyle = "Zonal";
    } else {
        team.pressingIntensity = 3;
        team.defensiveLine = 3;
        team.tempo = 3;
        team.width = opponent.markingStyle == "Hombre" ? 4 : 3;
        team.markingStyle = avgFitness < 62 ? "Zonal" : "Hombre";
    }

    if (chaseBackSpace) {
        team.matchInstruction = "Juego directo";
    } else if (team.tactics == "Offensive" && opponent.width <= 3) {
        team.matchInstruction = "Por bandas";
    } else if (team.tactics == "Defensive") {
        team.matchInstruction = "Bloque bajo";
    } else if (team.tactics == "Pressing" && avgFitness >= GOOD_FITNESS) {
        team.matchInstruction = "Contra-presion";
    } else if (avgFitness < 58) {
        team.matchInstruction = "Pausar juego";
    } else {
        team.matchInstruction = "Equilibrado";
    }

    if (profile.pressBias >= HIGH_PROFILE_BIAS && team.tactics == "Pressing") {
        team.pressingIntensity = max(team.pressingIntensity, 4);
        team.defensiveLine = max(team.defensiveLine, 4);
        if (avgFitness >= GOOD_FITNESS) team.matchInstruction = "Contra-presion";
    }
    if (profile.transitionBias >= HIGH_PROFILE_BIAS && team.tactics != "Defensive" && chaseBackSpace) {
        team.matchInstruction = "Juego directo";
        team.tempo = max(team.tempo, 4);
    }
    if (profile.widthBias >= HIGH_PROFILE_BIAS && team.tactics != "Defensive" && team.matchInstruction != "Juego directo") {
        team.width = max(team.width, 4);
        if (team.tactics != "Counter") team.matchInstruction = "Por bandas";
    }
    if (profile.blockBias >= HIGH_PROFILE_BIAS && team.tactics == "Defensive") {
        team.defensiveLine = min(team.defensiveLine, 2);
        team.markingStyle = "Zonal";
    }
    if (profile.controlBias >= HIGH_PROFILE_BIAS && team.tactics == "Balanced") {
        team.tempo = clampInt(team.tempo, 2, 3);
        team.width = clampInt(team.width, 2, 4);
        if (team.matchInstruction == "Equilibrado") team.markingStyle = "Zonal";
    }

    // Dificultad tactica frente al usuario.
    // No alterar el equilibrio de los enfrentamientos CPU contra CPU.
    if (myTeam != nullptr && &opponent == myTeam) {
        switch (currentCareerRuntimeContext().difficulty) {
            case GameDifficulty::Accessible:
                // Menor intensidad y ritmo frente al usuario.
                team.pressingIntensity =
                    max(1, team.pressingIntensity - 1);
                team.tempo = max(1, team.tempo - 1);
                break;

            case GameDifficulty::Normal:
                // Mantener exactamente la seleccion tactica existente.
                break;

            case GameDifficulty::Challenging:
                // Presionar mas solamente si el plantel puede sostenerlo.
                if (avgFitness >= 68 && unavailable < 4) {
                    team.pressingIntensity =
                        min(5, team.pressingIntensity + 1);
                }

                // Responder a rivales que presionan adelantados.
                if (opponentAggressive &&
                    team.tactics != "Defensive") {
                    team.matchInstruction = "Juego directo";
                    team.tempo = max(team.tempo, 4);
                }
                break;

            case GameDifficulty::Realistic:
                // Priorizar una administracion fisica sostenible.
                if (avgFitness < 70 || unavailable >= 3) {
                    team.pressingIntensity =
                        max(1, team.pressingIntensity - 1);

                    if (avgFitness < 62 &&
                        team.tactics != "Defensive") {
                        team.matchInstruction = "Pausar juego";
                    }
                } else if (opponentAggressive &&
                           team.tactics != "Defensive") {
                    // Salir de la presion sin exponer tanto la defensa.
                    team.matchInstruction = "Juego directo";
                    team.defensiveLine =
                        min(team.defensiveLine, 3);
                } else if (opponent.defensiveLine <= 2 &&
                           team.tactics != "Defensive") {
                    // Buscar amplitud contra bloques bajos.
                    team.matchInstruction = "Por bandas";
                    team.width = max(team.width, 4);
                }
                break;
        }
    }
}

bool applyInMatchCpuAdjustment(Team& team,
                               const Team& opponent,
                               int minute,
                               int goalsFor,
                               int goalsAgainst,
                               vector<string>* events,
                               int availablePlayers,
                               int cautionedPlayers,
                               int opponentAvailablePlayers,
                               int momentumScore,
                               bool facingHuman) {
    bool changed = false;
    int scoreDiff = goalsFor - goalsAgainst;
    int avgFitness = averageAvailableFitness(team);
    int opponentFitness = averageAvailableFitness(opponent);
    const TeamPersonalityProfile profile = buildTeamPersonalityProfile(team);
    const string initialTactics = team.tactics;

    const bool tacticalCooldownReady =
        minute - team.lastTacticalChangeMinute >= MIN_TACTICAL_CHANGE_INTERVAL;
    const bool emergencyTacticalChange =
        (scoreDiff <= -2 && minute >= 55) ||
        availablePlayers <= 10 ||
        (minute >= 80 && scoreDiff <= -1) ||
        (avgFitness < 48 && minute >= 72) ||
        (momentumScore <= -60 && minute >= 45);
    const bool strategicAdjustmentAllowed =
        tacticalCooldownReady || emergencyTacticalChange;

    string note;

    changed |= evaluateScoreSituation(team,
                                      opponent,
                                      profile,
                                      minute,
                                      scoreDiff,
                                      avgFitness,
                                      strategicAdjustmentAllowed,
                                      note);

    changed |= evaluateMomentumSituation(
        team,
        profile,
        minute,
        scoreDiff,
        avgFitness,
        momentumScore,
        strategicAdjustmentAllowed,
        note);

    changed |= evaluateOpponentFatigue(team,
                                       minute,
                                       scoreDiff,
                                       avgFitness,
                                       opponentFitness,
                                       strategicAdjustmentAllowed,
                                       note);

    changed |= evaluateNumericalAdvantage(team,
                                           minute,
                                           scoreDiff,
                                           opponentAvailablePlayers,
                                           strategicAdjustmentAllowed,
                                           note);

    changed |= evaluateFitnessSituation(team,
                                         minute,
                                         scoreDiff,
                                         avgFitness,
                                         note);

    changed |= evaluateRedCardSituation(team,
                                        availablePlayers,
                                        scoreDiff,
                                        note);

    changed |= evaluateDisciplineSituation(team,
                                             minute,
                                             cautionedPlayers,
                                             note);

    changed |= evaluateFinalPush(team,
                                 profile,
                                 minute,
                                 scoreDiff,
                                 avgFitness,
                                 note);

    // Ajustes tacticos segun dificultad, solo frente al usuario.
    // La politica existente se ejecuta primero y Normal no la altera.
    if (facingHuman && strategicAdjustmentAllowed) {
        const int previousPressing = team.pressingIntensity;
        const int previousTempo = team.tempo;
        const int previousDefensiveLine = team.defensiveLine;
        const string previousInstruction = team.matchInstruction;

        string difficultyNote;

        switch (currentCareerRuntimeContext().difficulty) {
            case GameDifficulty::Accessible:
                // Menor capacidad de intensificar la remontada.
                if (scoreDiff < 0 && minute >= 55) {
                    team.pressingIntensity =
                        max(1, team.pressingIntensity - 1);
                    team.tempo =
                        max(1, team.tempo - 1);

                    difficultyNote =
                        "el rival administra su presion y reduce el ritmo";
                }
                break;

            case GameDifficulty::Normal:
                // Conservar la respuesta tactica existente.
                break;

            case GameDifficulty::Challenging:
                if (scoreDiff < 0 &&
                    minute >= 50 &&
                    avgFitness >= 68 &&
                    availablePlayers >= 11) {
                    // Reaccion ofensiva con recursos fisicos suficientes.
                    team.pressingIntensity =
                        min(5, team.pressingIntensity + 1);
                    team.tempo =
                        min(5, team.tempo + 1);

                    difficultyNote =
                        "el rival intensifica la presion para remontar";
                } else if (scoreDiff > 0 && minute >= 70) {
                    // Proteger una ventaja en el tramo final.
                    team.defensiveLine =
                        max(1, team.defensiveLine - 1);

                    difficultyNote =
                        "el rival protege su ventaja retrasando la linea";
                }
                break;

            case GameDifficulty::Realistic:
                if (avgFitness < 62 && minute >= 60) {
                    // Reducir la exigencia con desgaste acumulado.
                    team.pressingIntensity =
                        max(1, team.pressingIntensity - 1);
                    team.tempo =
                        max(1, team.tempo - 1);

                    if (team.tactics != "Defensive") {
                        team.matchInstruction = "Pausar juego";
                    }

                    difficultyNote =
                        "el rival adapta su ritmo al desgaste fisico";
                } else if (scoreDiff > 0 && minute >= 70) {
                    // Gestionar el resultado con una linea mas prudente.
                    team.defensiveLine =
                        max(1, team.defensiveLine - 1);

                    difficultyNote =
                        "el rival ajusta su bloque para conservar la ventaja";
                }
                break;
        }

        const bool difficultyChanged =
            team.pressingIntensity != previousPressing ||
            team.tempo != previousTempo ||
            team.defensiveLine != previousDefensiveLine ||
            team.matchInstruction != previousInstruction;

        if (difficultyChanged) {
            changed = true;
            team.lastTacticalChangeMinute = minute;

            if (!difficultyNote.empty()) {
                if (!note.empty()) note += "; ";
                note += difficultyNote;
            }
        }
    }
    if (team.tactics != initialTactics) {
        team.lastTacticalChangeMinute = minute;
    }

    if (changed && events && !note.empty()) {
        events->push_back(to_string(minute) + "' Ajuste tactico: " + note);
    }
    return changed;
}

}  // namespace team_ai
