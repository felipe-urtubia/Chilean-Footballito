#include "career/domestic_calendar.h"
#include "career/season_cup.h"

#include <algorithm>
#include <charconv>
#include <set>
#include <tuple>

namespace domestic {
using namespace std;

namespace {
const vector<string> ranking2025{
    "Coquimbo Unido","CD Universidad Católica","CD O'Higgins","Club Universidad de Chile",
    "Audax Italiano","CD Palestino","CD Cobresal","CSD Colo-Colo","Huachipato FC","CD Ñublense",
    "Deportes Limache","Unión La Calera","Deportes La Serena","CD Everton",
    "Universidad de Concepción","Deportes Concepción"
};

array<int,4> groupSeeds(int g) { return {g,7-g,8+g,15-g}; }

int seedIndex(const vector<string>& seeds,const string& club) {
    return static_cast<int>(find(seeds.begin(),seeds.end(),club)-seeds.begin());
}

// Reservar los miércoles de Copa Chile, incluso los de las rondas sin sortear.
bool planWeeks(const Career& c,array<int,9>& weeks) {
    set<int> reserved;
    const int last=clamp(static_cast<int>(c.schedule.size()),8,26);
    const auto cupWeeks=season_cup::calendarWeeks(c);
    for (size_t r=static_cast<size_t>(max(0,c.cupRound));r<cupWeeks.size();++r)
        reserved.insert(cupWeeks[r]);
    int next=season_cup::nextWeek(c);
    for (int r=c.cupRound;cupWeeks.empty() && next && r<14;++r) {
        next=max(next,2+r*(last-2)/13);
        reserved.insert(next++);
    }
    vector<int> free;
    for (int w=max(8,c.currentWeek+1);w<=30;++w)
        if (!reserved.count(w)) free.push_back(w);
    if (free.size()<weeks.size()) return false;
    size_t i=0;
    for (size_t r=0;r<weeks.size();++r) {
        const int desired=9+2*static_cast<int>(r);
        while (free.size()-i>weeks.size()-r && free[i]<desired && free[i+1]<=desired) ++i;
        weeks[r]=free[i++];
    }
    return true;
}
} // namespace

void initialize(Career& c) {
    if (!c.cups.national) return;
    auto teams=c.getDivisionTeams("primera division");
    if (teams.size()!=16) return;
    auto& s=c.cups.super;
    if (!s.year && c.currentSeason==1 && c.currentWeek==1 && c.currentDate.year==2026 &&
        c.currentDate.month==1 && c.currentDate.day<=20) {
        array<string,4> clubs{"Huachipato FC","CD Universidad Católica","Coquimbo Unido","Deportes Limache"};
        if (all_of(clubs.begin(),clubs.end(),[&](const auto& name){return c.findTeamByName(name)!=nullptr;})) {
            s.year=2026;
            s.clubs=clubs;
        }
    }
    auto& l=c.cups.league;
    if (l.weeks[0]) return;
    // Tras los ascensos, los clubes recién llegados ocupan los últimos puestos.
    auto previous=l.seeds.empty() && c.currentSeason==1 ? ranking2025 : l.seeds;
    stable_sort(teams.begin(),teams.end(),[&](const Team* a,const Team* b){
        return seedIndex(previous,a->name)<seedIndex(previous,b->name);
    });
    l={};
    if (planWeeks(c,l.weeks)) for (const auto* t:teams) l.seeds.push_back(t->name);
}

void qualify(Career& c,Team* first,Team* second) {
    LeagueTable ranking;
    ranking.ruleId="primera division";
    for (auto* team:c.getDivisionTeams(ranking.ruleId)) ranking.addTeam(team);
    if (ranking.teams.size()!=16 || !first || !second || first==second) return;
    ranking.sortTable();
    auto& l=c.cups.league;
    auto& s=c.cups.super;
    s={};
    s.year=c.currentDate.year+1;
    set<string> used;
    vector<string> order;
    auto take=[&](const string& club){
        if (club.empty() || !c.findTeamByName(club) || !used.insert(club).second) return false;
        order.push_back(club);
        return true;
    };
    take(first->name);
    take(second->name);
    take(c.cupChampion);
    if (!take(l.champion)) for (const auto& club:l.finalists) if (take(club)) break;
    l={};
    for (auto* team:ranking.teams) {
        l.seeds.push_back(team->name);
        if (order.size()<4) take(team->name);
    }
    copy_n(order.begin(),4,s.clubs.begin());
    c.addNews("Supercopa de Chile "+to_string(s.year)+" · "+order[0]+" vs "+order[1]+
              " · "+order[2]+" vs "+order[3]);
}

string venue(const Career& c) {
    return c.cups.super.year==2027 ? "Francisco Sánchez Rumoroso" : "Sausalito";
}

Match superMatch(const Career& c,int round) {
    const auto& s=c.cups.super;
    if (!s.year || round<1 || round>3) return {};
    // Después de las ediciones confirmadas se reutiliza la ventana de 2026.
    const int final=s.year==2027 ? 24 : 25;
    if (round==3) return {s.finalists[0],s.finalists[1],"Final",3,final};
    int i=2*(round-1);
    return {s.clubs[i],s.clubs[i+1],"Semifinal "+to_string(round),round,final-6+round};
}

vector<Standing> table(const Career& c,int group) {
    const auto& l=c.cups.league;
    if (l.seeds.size()!=16 || group<0 || group>=4) return {};
    vector<Standing> rows;
    for (int seed:groupSeeds(group)) rows.push_back({seed});
    for (auto it=c.worldMatchHistory.rbegin();it!=c.worldMatchHistory.rend();++it) {
        if (it->season!=c.currentSeason) break;
        if (it->competition!=leagueName || it->round>6) continue;
        for (auto& row:rows) {
            bool home=it->homeTeam==l.seeds[row.seed];
            if (!home && it->awayTeam!=l.seeds[row.seed]) continue;
            int gf=home?it->homeGoals:it->awayGoals, ga=home?it->awayGoals:it->homeGoals;
            ++row.games;
            row.gf+=gf;
            row.ga+=ga;
            if (!home) row.away+=gf;
            if (gf>ga) ++row.wins;
            if (it->verdict!="Doble incomparecencia") row.points+=gf>ga?3:gf==ga?1:0;
        }
    }
    auto key=[&](const Standing& t) {
        return make_tuple(t.points,t.gf-t.ga,t.wins,t.gf,t.away,-l.reds[t.seed],-l.yellows[t.seed],-t.seed);
    };
    sort(rows.begin(),rows.end(),[&](const auto& a,const auto& b){ return key(a)>key(b); });
    return rows;
}

vector<Match> leagueMatches(const Career& c,int round) {
    const auto& l=c.cups.league;
    if (l.seeds.size()!=16 || round<1 || round>9) return {};
    int week=l.weeks[round-1];
    vector<Match> matches;
    if (round<=6) {
        constexpr int pairings[3][4]={{0,3,1,2},{2,0,3,1},{0,1,2,3}};
        const auto& p=pairings[(round-1)%3];
        for (int g=0;g<4;++g) {
            const auto seeds=groupSeeds(g);
            for (int i:{0,2}) {
                int a=seeds[p[i]],b=seeds[p[i+1]];
                if (round>3) swap(a,b);
                matches.push_back({l.seeds[a],l.seeds[b],string("Grupo ")+char('A'+g)+" · F"+to_string(round),round,0,week});
            }
        }
    } else if (round<=8 && l.played>=6) {
        array<int,4> winners;
        for (int g=0;g<4;++g) winners[g]=table(c,g).front().seed;
        sort(winners.begin(),winners.end());
        for (int i=0;i<2;++i) {
            int a=winners[3-i],b=winners[i];
            if (round==8) swap(a,b);
            matches.push_back({l.seeds[a],l.seeds[b],round==7?"Semifinal · ida":"Semifinal · vuelta",round,0,week});
        }
    } else if (round==9 && l.played>=8) {
        matches.push_back({l.finalists[0],l.finalists[1],"Final",9,0,week});
    }
    return matches;
}

vector<Match> upcoming(const Career& c,const Team& team) {
    vector<Match> out;
    for (int r=c.cups.super.played+1;r<=3;++r) {
        auto m=superMatch(c,r);
        if (!m.home.empty() && !m.away.empty() && m.involves(team.name)) out.push_back(m);
    }
    const auto& l=c.cups.league;
    if (seedIndex(l.seeds,team.name)==16 || l.seeds.empty()) return out;
    for (int r=l.played+1;r<=9;++r)
        for (const auto& m:leagueMatches(c,r)) if (m.involves(team.name)) out.push_back(m);
    return out;
}

bool busy(const Career& c,const Team& team,int week) {
    const auto& l=c.cups.league;
    if (l.seeds.empty() || week<=0) return false;
    auto it=find(l.weeks.begin(),l.weeks.end(),week);
    if (it==l.weeks.end() || seedIndex(l.seeds,team.name)==16) return false;
    const int round=static_cast<int>(it-l.weeks.begin())+1;
    if (round<=6) return true;
    for (const auto& m:leagueMatches(c,round)) if (m.involves(team.name)) return true;
    return false;
}

const Team* opponentToday(const Career& c) {
    if (!c.myTeam) return nullptr;
    const auto& s=c.cups.super;
    const auto& l=c.cups.league;
    auto opponent=[&](const Match& m) {
        return c.findTeamByName(m.home==c.myTeam->name?m.away:m.home);
    };
    if (s.year==c.currentDate.year && c.currentDate.month==1) {
        const auto m=superMatch(c,s.played+1);
        if (m.january==c.currentDate.day && m.involves(c.myTeam->name)) return opponent(m);
    }
    if (l.played<9 && l.weeks[l.played]==c.currentWeek && footballito_calendar::dayOfWeek(c.currentDate)==3)
        for (const auto& m:leagueMatches(c,l.played+1)) if (m.involves(c.myTeam->name)) return opponent(m);
    return nullptr;
}

vector<string> state(const Career& c) {
    const auto& s=c.cups.super;
    const auto& l=c.cups.league;
    vector<string> out{to_string(s.year),to_string(s.played)};
    auto club=[&](const string& name){ out.push_back(name.empty()?"-":name); };
    for (const auto& name:s.clubs) club(name);
    for (const auto& name:s.finalists) club(name);
    out.push_back(to_string(l.played));
    for (const auto& name:l.finalists) club(name);
    club(l.champion);
    for (int w:l.weeks) out.push_back(to_string(w));
    for (int r:l.reds) out.push_back(to_string(r));
    for (int y:l.yellows) out.push_back(to_string(y));
    out.insert(out.end(),l.seeds.begin(),l.seeds.end());
    return out;
}

bool restore(Career& c,const vector<string>& fields) {
    if (fields.size()!=53 && fields.size()!=69) return false;
    auto& s=c.cups.super;
    auto& l=c.cups.league;
    size_t i=0;
    bool valid=true;
    auto number=[&](int limit){
        const auto& field=fields[i++];
        int value=0;
        const auto end=field.data()+field.size();
        auto parsed=from_chars(field.data(),end,value);
        if (parsed.ec!=errc{} || parsed.ptr!=end || value<0 || value>limit) valid=false;
        return value;
    };
    auto club=[&](){
        const auto& name=fields[i++];
        return name=="-"?string{}:name;
    };
    s.year=number(9999);
    s.played=number(3);
    set<string> unique;
    for (auto& name:s.clubs) {
        name=club();
        if (s.year && (name.empty() || !unique.insert(name).second)) return false;
    }
    for (int j=0;j<2;++j) {
        auto& name=s.finalists[j];
        name=club();
        if (j<s.played ? (name!=s.clubs[2*j] && name!=s.clubs[2*j+1]) : !name.empty()) return false;
    }
    if (!s.year && s.played) return false;
    l.played=number(9);
    for (auto& name:l.finalists) name=club();
    l.champion=club();
    int previous=0;
    for (int& w:l.weeks) {
        w=number(30);
        if (fields.size()==69 ? w<=previous : w!=0) return false;
        previous=w;
    }
    for (int& r:l.reds) r=number(999);
    for (int& y:l.yellows) y=number(999);
    l.seeds.assign(fields.begin()+i,fields.end());
    unique.clear();
    for (const auto& name:l.seeds) if (name.empty() || !unique.insert(name).second) return false;
    if (!valid || (l.played && l.seeds.empty())) return false;
    for (const auto& name:l.finalists) if (l.played>=8 ? !unique.count(name) : !name.empty()) return false;
    if (l.played>=8 && l.finalists[0]==l.finalists[1]) return false;
    return l.played==9 ? l.champion==l.finalists[0] || l.champion==l.finalists[1] : l.champion.empty();
}
} // namespace domestic
