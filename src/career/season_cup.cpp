#include "career/season_cup.h"
#include "career/club_management.h"
#include "utils/utils.h"

#include <algorithm>
#include <array>
#include <random>
#include <set>
#include <tuple>

namespace season_cup {
using namespace std;

namespace {
const array<array<string,4>,8> kGroups{{
    {"San Marcos de Arica","Club Deportes Iquique","Coquimbo Unido","Deportes Limache"},
    {"Deportes Copiapó","San Luis de Quillota","CD Universidad Católica","CD Everton"},
    {"Deportes Antofagasta","CD Cobreloa","CD Cobresal","Deportes La Serena"},
    {"Unión San Felipe","Santiago Wanderers","Club Universidad de Chile","Unión La Calera"},
    {"Deportes Recoleta","Unión Española","CSD Colo-Colo","CD O'Higgins"},
    {"Rangers de Talca","Curicó Unido","CD Ñublense","Universidad de Concepción"},
    {"Deportes Santa Cruz","Magallanes","CD Palestino","Audax Italiano"},
    {"Deportes Temuco","CD Puerto Montt","Huachipato FC","Deportes Concepción"}
}};

bool isNationalClub(const Career& c,const string& name) {
    return c.findTeamByName(name)!=nullptr;
}

vector<pair<string,string>> groupFixtures(const Career& c,int round) {
    vector<pair<string,string>> out;
    if (round<1 || round>6) return out;
    const array<array<int,2>,2> first{{{0,1},{2,3}}};
    const array<array<int,2>,2> second{{{0,2},{1,3}}};
    const array<array<int,2>,2> third{{{0,3},{1,2}}};
    const auto& pairings=round<=2 ? first : round<=4 ? second : third;
    const bool reverse=round%2==0;
    for (const auto& group:kGroups) {
        for (const auto& pairing:pairings) {
            const string& home=group[reverse?pairing[1]:pairing[0]];
            const string& away=group[reverse?pairing[0]:pairing[1]];
            if (isNationalClub(c,home) && isNationalClub(c,away)) out.emplace_back(home,away);
        }
    }
    return out;
}

struct GroupRow { string club; int points=0,gf=0,ga=0,wins=0,away=0,reds=0,yellows=0; };

vector<GroupRow> groupTable(const Career& c,int group) {
    vector<GroupRow> rows;
    if (group<0 || group>=static_cast<int>(kGroups.size())) return rows;
    for (const auto& club:kGroups[static_cast<size_t>(group)])
        if (isNationalClub(c,club)) rows.push_back({club});
    for (const auto& match:c.worldMatchHistory) {
        if (match.season!=c.currentSeason || match.competition!="Copa Chile" ||
            match.round<1 || match.round>6) continue;
        auto home=find_if(rows.begin(),rows.end(),[&](const auto& row){return row.club==match.homeTeam;});
        auto away=find_if(rows.begin(),rows.end(),[&](const auto& row){return row.club==match.awayTeam;});
        if (home==rows.end() || away==rows.end()) continue;
        home->gf+=match.homeGoals; home->ga+=match.awayGoals;
        away->gf+=match.awayGoals; away->ga+=match.homeGoals; away->away+=match.awayGoals;
        if (match.homeGoals>match.awayGoals) {home->points+=3; ++home->wins;}
        else if (match.homeGoals<match.awayGoals) {away->points+=3; ++away->wins;}
        else {++home->points; ++away->points;}
    }
    const auto key=[](const GroupRow& row) {
        return make_tuple(row.points,row.gf-row.ga,row.wins,row.gf,row.away,-row.reds,-row.yellows);
    };
    sort(rows.begin(),rows.end(),[&](const auto& a,const auto& b){return key(a)>key(b);});
    return rows;
}

vector<string> knockoutNext(const Career& c) {
    vector<string> out;
    for (int group=0;group<8;++group) {
        const auto rows=groupTable(c,group);
        if (rows.size()>=2) {out.push_back(rows[0].club); out.push_back(rows[1].club);}
    }
    if (out.size()!=16) return {};
    const vector<pair<int,int>> mapping{{0,5},{1,7},{2,4},{3,6},{4,1},{5,3},{6,0},{7,2}};
    vector<string> bracket;
    for (const auto& [winner,runner]:mapping) {
        bracket.push_back(out[2*winner]);
        bracket.push_back(out[2*runner+1]);
    }
    return bracket;
}

}

vector<int> calendarWeeks(const Career& c) {
    if (!officialNational(c)) return {};
    if (c.schedule.size()<=13) return {1,2,3,4,5,6,7,8,9,10,11,12,13};
    return {2,3,4,5,6,7,9,10,11,12,13,14,16};
}

int matches(int clubs) {
    if (clubs<2) return 0;
    int previous=1;
    while (previous<=(clubs-1)/2) previous*=2;
    return clubs-previous;
}

string stage(int clubs) {
    switch (clubs) {
        case 2: return "Final";
        case 4: return "Semifinales";
        case 8: return "Cuartos de final";
        case 16: return "Octavos de final";
        case 32: return "Dieciseisavos";
        case 64: return "Ronda de 64";
        default: return clubs>64 ? "Preliminar" : "Eliminatoria";
    }
}

string label(const Career& c) {
    if (c.cups.playingSuper) return domestic::superName;
    if (c.cups.playingLeague) return domestic::leagueName;
    return c.cups.national ? "Copa Chile" : "Copa";
}

void shuffleRound(Career& c) {
    c.cups.drawn=0;
    if (officialNational(c) || c.cupRemainingTeams.size()<2) return;
    mt19937 random(static_cast<unsigned>(randInt(1,1000000000)));
    shuffle(c.cupRemainingTeams.begin(),c.cupRemainingTeams.end(),random);
}

bool startNational(Career& c) {
    vector<string> entrants;
    for (const auto& group:kGroups) for (const auto& name:group) {
        if (!isNationalClub(c,name)) return false;
        entrants.push_back(name);
    }
    const auto first=c.getDivisionTeams("primera division");
    const auto second=c.getDivisionTeams("primera b");
    if (first.size()!=16 || second.size()!=16 ||
        (c.myTeam && !isNationalClub(c,c.myTeam->name))) return false;
    if (c.activeDivision=="liga experimental" || c.schedule.size()<8) return false;
    c.cupActive=true;
    c.cups.national=true;
    c.cupRound=0;
    c.cupChampion.clear();
    c.cupRemainingTeams=std::move(entrants);
    c.cups.drawn=16;
    c.cups.playedWeek=0;
    return true;
}

int weekday(const Career& c) {
    // Las copas locales de calendario mínimo sin partidos de liga conservan su cierre.
    if (!c.cups.national && c.currentWeek==1 && !c.schedule.empty() && c.schedule.front().empty()) return 7;
    return 3;
}

int nextWeek(const Career& c) {
    if (!c.cupActive || c.cupRemainingTeams.size()<2) return 0;
    const int last=static_cast<int>(c.schedule.size());
    int target=0;
    if (officialNational(c)) {
        const auto weeks=calendarWeeks(c);
        if (c.cupRound>=0 && c.cupRound<static_cast<int>(weeks.size())) target=weeks[static_cast<size_t>(c.cupRound)];
    } else {
        target=c.cupRound==0 ? 1 : min(last,c.cupRound*4);
    }
    int week=officialNational(c) ? max(target,c.currentWeek) : max({target,c.cups.playedWeek+1,c.currentWeek});
    if (week==c.currentWeek && weekday(c)==3) {
        // Si una partida anterior ya jugó liga el lunes o el martes, no retroceder
        // el calendario ni volver a disputar ese partido al migrar el sorteo.
        if (footballito_calendar::dayOfWeek(footballito_calendar::leagueDateAnchor(c))>3) ++week;
        else for (auto it=c.worldMatchHistory.rbegin();it!=c.worldMatchHistory.rend();++it) {
            if (it->season!=c.currentSeason || it->week!=c.currentWeek) break;
            if (it->competition!="Liga") continue;
            const auto end=c.cupRemainingTeams.begin()+2*pairs(c);
            if (find(c.cupRemainingTeams.begin(),end,it->homeTeam)!=end ||
                find(c.cupRemainingTeams.begin(),end,it->awayTeam)!=end) {
                ++week;
                break;
            }
        }
    }
    return week;
}

bool scheduled(const Career& c) {
    return c.cupActive && c.currentWeek>=1 && c.currentWeek<=static_cast<int>(c.schedule.size()) &&
           !footballito_calendar::isPreseason(c) && nextWeek(c)==c.currentWeek;
}

bool today(const Career& c) {
    return scheduled(c) && footballito_calendar::dayOfWeek(c.currentDate)==weekday(c);
}

void completeDraw(Career& c) {
    if (officialNational(c) || !c.cupActive || c.cups.drawn>=pairs(c)) return;
    while (draw(c,0)) {}
    c.addNews("Sorteo de Copa Chile · "+status(c));
}

static string matchDate(const Career& c) {
    auto date=footballito_calendar::leagueDateAnchor(c);
    int days=weekday(c)-footballito_calendar::dayOfWeek(date)+7*(nextWeek(c)-c.currentWeek);
    if (days<0) days+=7;
    for (int i=0;i<days && i<400;++i) footballito_calendar::advanceOneDay(date);
    const string day=weekday(c)==3?"miércoles ":"domingo ";
    return day+to_string(date.day)+"/"+to_string(date.month)+"/"+to_string(date.year)+" 20:30";
}

bool draw(Career& c,int ball) {
    if (officialNational(c) || !c.cupActive || ball<0 || ball>2 || c.cups.drawn>=pairs(c)) return false;
    auto& pool=c.cupRemainingTeams;
    const size_t start=2*c.cups.drawn;
    // El bombo se mezcla una sola vez. Las bolillas toman un rival de distintos
    // puntos de la parte aún oculta y nunca cambian un cruce que ya se mostró.
    // Los pases directos se asignan al mezclar el bombo. La elección de rivales
    // no puede añadir un partido a un club que ya tuvo liga esta semana.
    const size_t other=start+1+(2*pairs(c)-start-2)*ball/2;
    swap(pool[start+1],pool[other]);
    ++c.cups.drawn;
    return true;
}

string status(const Career& c) {
    if (!c.cupActive) return c.cupChampion.empty() ? "Finalizada sin campeón" : "Campeón · "+c.cupChampion;
    if (officialNational(c)) {
        if (c.cupRound<6) return "Fase de grupos · Jornada "+to_string(c.cupRound+1)+" de 6 · 32 clubes · 20:30";
        return nationalPhase(c)+" · "+matchDate(c);
    }
    const auto& clubs=c.cupRemainingTeams;
    string out=stage(static_cast<int>(clubs.size()))+" · "+matchDate(c);
    if (!c.myTeam) return out;
    auto it=find(clubs.begin(),clubs.end(),c.myTeam->name);
    if (it==clubs.end()) return out+" · Tu club quedó eliminado";
    const int pos=static_cast<int>(it-clubs.begin());
    const int drawn=c.cups.national?c.cups.drawn:pairs(c);
    if (pos>=2*drawn && drawn<pairs(c)) return out+" · Sorteo pendiente";
    if (pos>=2*pairs(c)) return out+" · Pase directo";
    return out+" · Rival: "+clubs[pos^1];
}

string superStatus(const Career& c) {
    const auto& s=c.cups.super;
    if (!s.year) return "Próxima edición en enero";
    for (auto it=c.cups.honours.rbegin();it!=c.cups.honours.rend();++it)
        if (it->season==c.currentSeason && it->competition==domestic::superName) return "Campeón · "+it->club;
    auto m=domestic::superMatch(c,s.played+1);
    return m.stage+" · "+to_string(m.january)+"/01/"+to_string(s.year)+" 19:00 · "+domestic::venue(c);
}

vector<string> fixtures(const Career& c) {
    vector<string> rows;
    if (!c.cupActive) return rows;
    if (officialNational(c)) {
        if (c.cupRound<6) {
            const auto games=nationalFixtures(c,c.cupRound+1);
            for (const auto& [home,away]:games) {
                const bool mine=c.myTeam && (home==c.myTeam->name || away==c.myTeam->name);
                rows.push_back((mine?"★  ":"")+home+"   vs   "+away);
            }
            return rows;
        }
    }
    const auto& pool=c.cupRemainingTeams;
    const int visible=c.cups.national?min(pairs(c),c.cups.drawn):pairs(c);
    for (int i=0;i<visible;++i) {
        const auto& a=pool[2*i];
        const auto& b=pool[2*i+1];
        const bool mine=c.myTeam && (a==c.myTeam->name || b==c.myTeam->name);
        rows.push_back((mine?"★  ":"")+to_string(i+1)+"     "+a+"   vs   "+b);
    }
    if (visible==pairs(c))
        for (size_t i=2*visible;i<pool.size();++i)
            rows.push_back((c.myTeam && pool[i]==c.myTeam->name?string("★  "):"")+"Pase directo   ·   "+pool[i]);
    return rows;
}

vector<pair<string,string>> nationalFixtures(const Career& c,int round) {
    if (!officialNational(c) || round<1 || round>6) return {};
    return groupFixtures(c,round);
}

vector<string> nationalQualified(const Career& c) {
    return knockoutNext(c);
}

string nationalPhase(const Career& c) {
    if (c.cupRound<6) return "Fase de grupos";
    const int stageRound=c.cupRound-6;
    if (stageRound<=2) return "Octavos de final";
    if (stageRound<=4) return "Cuartos de final";
    if (stageRound<=6) return "Semifinales";
    return "Final";
}

vector<string> results(const Career& c) {
    vector<string> rows;
    for (auto it=c.worldMatchHistory.rbegin();it!=c.worldMatchHistory.rend();++it) {
        const auto& m=*it;
        if (m.competition!="Copa Chile" && m.competition!=domestic::superName &&
            m.competition!=domestic::leagueName && m.competition!="Copa") continue;
        const string round=(m.competition==domestic::superName ? "Supercopa · " :
            m.competition==domestic::leagueName ? "C. Liga · " : "")+
            (!m.groupLabel.empty()?m.groupLabel:"R"+to_string(m.round));
        string line="T"+to_string(m.season)+" · "+round+"    "+m.homeTeam+"  "+to_string(m.homeGoals)+
                    " - "+to_string(m.awayGoals)+"  "+m.awayTeam;
        if (m.verdict.find("Global")==0 || m.verdict.find("Penales")==0) {
            line+="    ·    "+m.verdict;
        } else if (m.verdict.find("incomparecencia")!=string::npos) {
            line+="    ·    Incomparecencia";
        }
        rows.push_back(line);
        if (rows.size()>=270) break;
    }
    return rows;
}

void honour(Career& c,const string& competition,const string& club,const string& detail) {
    if (club.empty()) return;
    auto& medals=c.cups.honours;
    for (const auto& item:medals)
        if (item.season==c.currentSeason && item.competition==competition) return;
    club_management::champion(c,club,competition);
    medals.push_back({c.currentSeason,competition,club,detail});
    if (medals.size()>120) medals.erase(medals.begin());
    c.addNews(competition+" · "+club+" levanta el trofeo. "+detail);
}

} // namespace season_cup
