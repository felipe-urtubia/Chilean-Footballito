#include "career/career_service.h"
#include "career/club_management.h"
#include "career/season_cup.h"
#include "week_match_helpers.h"
#include "ai/team_ai.h"

#include "career/career_runtime.h"
#include "career/match_analysis_store.h"
#include "simulation.h"
#include "utils.h"

#include <algorithm>
#include <string>
#include <vector>

using namespace std;

namespace {
struct TeamTableSnapshot {
    int points;
    int goalsFor;
    int goalsAgainst;
    int awayGoals;
    int wins;
    int draws;
    int losses;
    int yellowCards;
    int redCards;
    vector<HeadToHeadRecord> headToHead;
};

TeamTableSnapshot captureTableState(const Team& team) {
    return {team.points, team.goalsFor, team.goalsAgainst, team.awayGoals, team.wins, team.draws,
            team.losses, team.yellowCards, team.redCards, team.headToHead};
}

void restoreTableState(Team& team, const TeamTableSnapshot& snapshot) {
    team.points = snapshot.points;
    team.goalsFor = snapshot.goalsFor;
    team.goalsAgainst = snapshot.goalsAgainst;
    team.awayGoals = snapshot.awayGoals;
    team.wins = snapshot.wins;
    team.draws = snapshot.draws;
    team.losses = snapshot.losses;
    team.yellowCards = snapshot.yellowCards;
    team.redCards = snapshot.redCards;
    team.headToHead = snapshot.headToHead;
}

void maybeInvokeIdle() {
    if (IdleCallback callback = idleCallback()) {
        callback();
    }
}

struct Tie {
    Team* winner = nullptr;
    string score;
    string playerOfTheMatch;
    string weather;
    int homeShotsOnTarget = 0;
    int awayShotsOnTarget = 0;
    int homeXgTenths = 0;
    int awayXgTenths = 0;
};

struct Shootout {
    int home = 0;
    int away = 0;
    vector<string> kicks;
};

Shootout resolveShootout(int homeStrength, int awayStrength) {
    Shootout out;
    const auto probability = [](int strength) {
        return clampInt(70 + (strength - 60) / 2, 55, 90);
    };
    const int homeProbability = probability(homeStrength);
    const int awayProbability = probability(awayStrength);
    const auto kick = [](int chance) { return randInt(1, 100) <= chance; };
    const auto addRound = [&](int round, bool homeGoal, bool awayGoal) {
        out.home += homeGoal ? 1 : 0;
        out.away += awayGoal ? 1 : 0;
        out.kicks.push_back("R" + to_string(round) + " " + (homeGoal ? "G" : "X") + "-" +
                            (awayGoal ? "G" : "X"));
    };

    for (int round = 1; round <= 5; ++round) {
        addRound(round, kick(homeProbability), kick(awayProbability));
        const int remaining = 5 - round;
        if (out.home > out.away + remaining || out.away > out.home + remaining) break;
    }

    for (int round = 6; out.home == out.away && round <= 20; ++round)
        addRound(round, kick(homeProbability), kick(awayProbability));

    // Evitar un bucle infinito si todos los lanzamientos empatan.
    if (out.home == out.away) {
        if (homeStrength >= awayStrength) ++out.home;
        else ++out.away;
        out.kicks.push_back("Desempate por fortaleza");
    }
    return out;
}

string shootoutLine(const Shootout& shootout) {
    string line = "Serie de penales: ";
    for (size_t i = 0; i < shootout.kicks.size(); ++i) {
        if (i) line += " | ";
        line += shootout.kicks[i];
    }
    return line;
}

string xgText(int tenths) {
    return to_string(max(0,tenths)/10) + "." + to_string(max(0,tenths)%10);
}

string cupNews(const string& prefix,const Tie& outcome) {
    string news=prefix+" · "+outcome.score;
    news+=" · xG "+xgText(outcome.homeXgTenths)+"-"+xgText(outcome.awayXgTenths);
    news+=" · Arco "+to_string(outcome.homeShotsOnTarget)+"-"+to_string(outcome.awayShotsOnTarget);
    if (!outcome.playerOfTheMatch.empty()) news+=" · Figura: "+outcome.playerOfTheMatch;
    if (!outcome.weather.empty() && outcome.weather!="No disputado") news+=" · Clima: "+outcome.weather;
    return news;
}

// Una eliminatoria conserva el desgaste, los goles individuales y la disciplina,
// pero nunca concede puntos, victorias ni goles en la tabla de liga.
Tie playTie(Career& c,Team& home,Team& away) {
    team_ai::prepareFormations(c,home,away);
    const int time=c.cups.playingSuper?domestic::superKickoff:footballito_calendar::cupKickoff;
    const int round=c.cups.playingLeague;
    const int nationalRound=c.cups.playingNational;
    const bool officialNational=c.cups.playingNational!=0;
    const bool neutral=c.cups.playingSuper || round==9 || nationalRound==13;
    const bool knockout=!officialNational || (round==0 && nationalRound>=7) || round>=8 || c.cups.playingSuper;
    const bool decisive=(!officialNational && round==0) || round==9 ||
        (round>=8 && round%2==0) || nationalRound==13 || (nationalRound>=8 && nationalRound%2==0);
    footballito_calendar::MatchRotation homeRotation(c,home,time);
    footballito_calendar::MatchRotation awayRotation(c,away,time);
    const auto homeState=captureTableState(home);
    const auto awayState=captureTableState(away);
    const bool managed=&home==c.myTeam || &away==c.myTeam;
    const bool verbose=managed && weekSimulationPresentation()==WeekSimulationPresentation::Detailed;
    emitUiMessage(home.name+" vs "+away.name);
    const auto homeBans=career_week_matches::matchSuspensions(home);
    const auto awayBans=career_week_matches::matchSuspensions(away);
    const bool live=managed && weekSimulationPresentation()==WeekSimulationPresentation::MatchCenter;
    auto result=live ? career_week_matches::playInteractive(c,&home,&away,&home==c.myTeam,true,neutral,nullptr)
                     : playMatch(&c,home,away,verbose,true,neutral);
    career_week_matches::serveMatchSuspensions(home,homeBans);
    career_week_matches::serveMatchSuspensions(away,awayBans);
    restoreTableState(home,homeState);
    restoreTableState(away,awayState);
    Tie outcome;
    outcome.score=home.name+"  "+to_string(result.homeGoals)+" - "+to_string(result.awayGoals)+"  "+away.name;
    outcome.playerOfTheMatch=result.report.playerOfTheMatch;
    outcome.weather=result.weather;
    outcome.homeShotsOnTarget=result.stats.homeShotsOnTarget;
    outcome.awayShotsOnTarget=result.stats.awayShotsOnTarget;
    outcome.homeXgTenths=max(0,static_cast<int>(result.stats.homeExpectedGoals*10.0+0.5));
    outcome.awayXgTenths=max(0,static_cast<int>(result.stats.awayExpectedGoals*10.0+0.5));
    int aTotal=result.homeGoals,bTotal=result.awayGoals;
    if (round && round<=6) {
        auto& l=c.cups.league;
        for (size_t i=0;i<l.seeds.size();++i) {
            if (l.seeds[i]!=home.name && l.seeds[i]!=away.name) continue;
            const bool local=l.seeds[i]==home.name;
            l.reds[i]+=local?result.stats.homeRedCards:result.stats.awayRedCards;
            l.yellows[i]+=local?result.stats.homeYellowCards:result.stats.awayYellowCards;
        }
    }
    string summary;
    if (round==8 || (nationalRound>=8 && nationalRound<=12 && nationalRound%2==0)) {
        for (auto it=c.worldMatchHistory.rbegin();it!=c.worldMatchHistory.rend();++it) {
            if (it->season!=c.currentSeason) break;
            const bool priorLeague=round==8 && it->competition==domestic::leagueName && it->round==7;
            const bool priorNational=nationalRound>=8 && it->competition=="Copa Chile" &&
                it->round==nationalRound-1;
            if ((priorLeague || priorNational) &&
                it->homeTeam==away.name && it->awayTeam==home.name) {
                aTotal+=it->awayGoals;
                bTotal+=it->homeGoals;
                break;
            }
        }
        summary="Global "+to_string(aTotal)+"-"+to_string(bTotal)+" · ";
    }
    if (result.verdict=="Doble incomparecencia" && !round && !c.cups.playingSuper) {
        outcome.score+=" · Doble incomparecencia";
    } else if (knockout && decisive && aTotal!=bTotal) {
        outcome.winner=aTotal>bTotal?&home:&away;
        if (round==8 || nationalRound>=8) summary+=outcome.winner->name;
    } else if (knockout && decisive) {
        const int strengthA=teamPenaltyStrength(home), strengthB=teamPenaltyStrength(away);
        const Shootout shootout=resolveShootout(strengthA,strengthB);
        outcome.winner=shootout.home>shootout.away?&home:&away;
        result.verdict="Penales "+to_string(shootout.home)+"-"+to_string(shootout.away)+" · "+outcome.winner->name;
        result.reportLines.push_back(shootoutLine(shootout));
        summary+=result.verdict;
    }
    if (!summary.empty()) {
        result.verdict=summary;
        result.reportLines.push_back(result.verdict);
        outcome.score+=" · "+result.verdict;
    }
    emitUiMessage(outcome.score);
    career_match_analysis::storeMatchAnalysis(c,home,away,result,true);
    career_week_matches::updateRivalMemoryForUserMatch(c,home,away,result);
    if (managed && !summary.empty()) c.lastMatchAnalysis+=" · "+result.verdict;
    return outcome;
}
} // namespace

void CareerService::simulateSeasonCupRound() {
    Career& c=career_;
    if (!c.cupActive || (c.currentWeek>0 && c.cups.playedWeek==c.currentWeek)) return;
    if (season_cup::officialNational(c)) {
        c.cups.playedWeek=c.currentWeek;
        if (c.cupRound<6) {
            const int groupRound=c.cupRound+1;
            const auto games=season_cup::nationalFixtures(c,groupRound);
            c.cups.playingNational=groupRound;
            c.cups.phase="Jornada de grupos "+to_string(groupRound);
            for (const auto& [homeName,awayName]:games) {
                auto* home=c.findTeamByName(homeName);
                auto* away=c.findTeamByName(awayName);
                if (!home || !away) continue;
                maybeInvokeIdle();
                auto outcome=playTie(c,*home,*away);
                if (home==c.myTeam || away==c.myTeam)
                    c.addNews(cupNews("Copa Chile · Jornada "+to_string(groupRound),outcome));
            }
            ++c.cupRound;
            c.cups.playingNational=0;
            c.cups.phase.clear();
            if (c.cupRound==6) {
                c.cupRemainingTeams=season_cup::nationalQualified(c);
                c.cups.drawn=season_cup::pairs(c);
                if (c.cupRemainingTeams.size()!=16) {
                    c.cupActive=false;
                    c.cupChampion.clear();
                }
            }
            return;
        }
        const int nationalRound=c.cupRound+1;
        const int games=static_cast<int>(c.cupRemainingTeams.size())/2;
        if (!games) return;
        const string phase= nationalRound==13 ? "Final" :
            nationalRound<=8 ? string("Octavos de final · ")+(nationalRound%2?"ida":"vuelta") :
            nationalRound<=10 ? string("Cuartos de final · ")+(nationalRound%2?"ida":"vuelta") :
            string("Semifinales · ")+(nationalRound%2?"ida":"vuelta");
        c.cups.playingNational=nationalRound;
        c.cups.phase=phase;
        vector<string> next;
        string finalScore;
        for (int i=0;i<games;++i) {
            auto* first=c.findTeamByName(c.cupRemainingTeams[static_cast<size_t>(2*i)]);
            auto* second=c.findTeamByName(c.cupRemainingTeams[static_cast<size_t>(2*i+1)]);
            if (!first || !second) continue;
            Team* home=nationalRound%2 ? second : first;
            Team* away=nationalRound%2 ? first : second;
            maybeInvokeIdle();
            auto outcome=playTie(c,*home,*away);
            if (nationalRound==13) finalScore=outcome.score;
            if (outcome.winner && (nationalRound%2==0 || nationalRound==13)) next.push_back(outcome.winner->name);
            if (home==c.myTeam || away==c.myTeam) c.addNews(cupNews("Copa Chile · "+phase,outcome));
        }
        ++c.cupRound;
        c.cups.playingNational=0;
        c.cups.phase.clear();
        if (nationalRound==13) {
            c.cupActive=false;
            c.cupRemainingTeams.clear();
            c.cups.drawn=0;
            if (next.empty()) {
                c.cupChampion.clear();
                c.addNews("Copa Chile · Finalizada sin campeón por doble incomparecencia.");
            } else {
                c.cupChampion=next.front();
                season_cup::honour(c,"Copa Chile",c.cupChampion,finalScore);
                emitUiMessage("Campeón de Copa Chile · "+c.cupChampion);
            }
        } else if (nationalRound%2==0) {
            c.cupRemainingTeams=std::move(next);
            c.cups.drawn=season_cup::pairs(c);
        }
        return;
    }
    auto alive=season_cup::participants(c);
    const int count=static_cast<int>(alive.size());
    const int games=c.cups.national ? season_cup::matches(count) : count/2;
    const auto title=season_cup::label(c);
    const auto round=season_cup::stage(count);
    ++c.cupRound;
    c.cups.playedWeek=c.currentWeek;
    emitUiMessage("--- "+title+" · "+round+" ---");
    vector<string> next;
    for (int i=2*games;i<count;++i) {
        next.push_back(alive[i]->name);
        if (alive[i]==c.myTeam) c.addNews(title+" · Pase directo para "+alive[i]->name+".");
    }
    string finalScore;
    for (int i=0;i<2*games;i+=2) {
        maybeInvokeIdle();
        auto outcome=playTie(c,*alive[i],*alive[i+1]);
        if (outcome.winner) next.push_back(outcome.winner->name);
        if (count==2) finalScore=outcome.score;
        if (alive[i]==c.myTeam || alive[i+1]==c.myTeam)
            c.addNews(cupNews(title+" · "+round,outcome));
    }
    c.cupRemainingTeams=std::move(next);
    c.cups.drawn=0;
    c.cupActive=c.cupRemainingTeams.size()>1;
    if (c.cupActive) {
        season_cup::shuffleRound(c);
        if (c.cups.national) c.addNews("Copa Chile · Nuevo sorteo disponible en Liga > Copas.");
    } else if (c.cupRemainingTeams.empty()) {
        c.cupChampion.clear();
        c.addNews(title+" · Finalizada sin campeón por doble incomparecencia.");
    } else {
        c.cupChampion=c.cupRemainingTeams.front();
        season_cup::honour(c,title,c.cupChampion,finalScore);
        emitUiMessage("Campeón de "+title+" · "+c.cupChampion);
    }
}

void season_cup::finishSeason(Career& c,Team* first,Team* runnerUp) {
    if (!c.cups.national || c.cups.super.year>c.currentDate.year) return;
    const int savedWeek=c.currentWeek;
    if (!first && c.activeDivision!="primera division") {
        auto teams=c.getDivisionTeams("primera division");
        if (teams.size()<2) return;
        // En las divisiones de calendario corto, completar las fechas pendientes
        // de Primera antes de determinar el título. El servicio omite resultados ya registrados.
        const int rounds=2*(static_cast<int>(teams.size())-1+static_cast<int>(teams.size()%2));
        const int last=static_cast<int>(c.schedule.size());
        for (int week=last+1;week<=rounds;++week) {
            c.currentWeek=week;
            for (int day=1;day<=7;++day) {
                if (!footballito_calendar::advanceDay(c)) { c.currentWeek=savedWeek; return; }
                domestic::playToday(c);
                CareerService(c).simulateBackgroundDivisionWeek("primera division",day,false);
            }
            for (auto* team:teams) healInjuries(*team,false);
        }
        c.currentWeek=savedWeek;
        LeagueTable table;
        table.ruleId="primera division";
        for (auto* t:teams) table.addTeam(t);
        table.sortTable();
        first=table.teams[0];
        runnerUp=table.teams[1];
        if (first->points==runnerUp->points) {
            Team a=*first,b=*runnerUp;
            const auto tie=playMatch(a,b,false,true,true);
            if (tie.awayGoals>tie.homeGoals || (tie.awayGoals==tie.homeGoals &&
                teamPenaltyStrength(b)>teamPenaltyStrength(a))) swap(first,runnerUp);
        }
        honour(c,"Primera Division",first->name,"Campeón de Primera División");
    }
    domestic::qualify(c,first,runnerUp);
}

void domestic::playToday(Career& c) {
    auto& s=c.cups.super;
    auto& l=c.cups.league;
    vector<Match> games;
    const bool january=footballito_calendar::isPreseason(c);
    if (january) {
        auto m=superMatch(c,s.played+1);
        if (s.year!=c.currentDate.year || m.january!=c.currentDate.day) return;
        games.push_back(m);
    } else {
        if (l.played>=9 || l.weeks[l.played]!=c.currentWeek ||
            footballito_calendar::dayOfWeek(c.currentDate)!=3) return;
        games=leagueMatches(c,l.played+1);
    }
    if (games.empty()) return;
    const string title=january?superName:leagueName;
    for (size_t i=0;i<games.size();++i) {
        const auto& m=games[i];
        auto* home=c.findTeamByName(m.home);
        auto* away=c.findTeamByName(m.away);
        if (!home || !away) return;
        maybeInvokeIdle();
        c.cups.phase=m.stage;
        if (january) c.cups.playingSuper=m.round;
        else c.cups.playingLeague=m.round;
        emitUiMessage("--- "+title+" · "+m.stage+" ---");
        const auto outcome=playTie(c,*home,*away);
        c.cups.playingSuper=c.cups.playingLeague=0;
        c.cups.phase.clear();
        if (c.myTeam==home || c.myTeam==away) c.addNews(cupNews(title+" · "+m.stage,outcome));
        if (!outcome.winner) continue;
        if (january && m.round<3) s.finalists[m.round-1]=outcome.winner->name;
        else if (!january && m.round==8) l.finalists[i]=outcome.winner->name;
        else if (m.stage=="Final") {
            if (!january) l.champion=outcome.winner->name;
            season_cup::honour(c,title,outcome.winner->name,outcome.score);
        }
    }
    if (january) ++s.played;
    else ++l.played;
}
