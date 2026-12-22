#include "career/fixture_rest.h"
#include "career/league_fixture_dates.h"
#include "career/club_management.h"

#include <algorithm>
#include <cstdio>
#include <limits>

namespace footballito_calendar {
namespace {
constexpr int dayMinutes=24*60;
constexpr int freeSlot=std::numeric_limits<int>::max()/2;

int ordinal(const Date& d) {
    const int y=d.year-1;
    int result=365*y+y/4-y/100+y/400+d.day;
    for (int m=1;m<d.month;++m) result+=daysInMonth(d.year,m);
    return result;
}

bool parseDate(const std::string& text,Date& d) {
    return std::sscanf(text.c_str(),"%d/%d/%d",&d.day,&d.month,&d.year)==3 && isValidDate(d);
}

bool involves(const WorldMatchRecord& m,const Team& t) {
    return m.homeTeam==t.name || m.awayTeam==t.name;
}

int lastStart(const Career& c,const Team& t,int skipLeagueWeek) {
    // Los marcadores de la partida son la referencia incluso tras recargar a mitad de semana.
    for (auto it=c.worldMatchHistory.rbegin();it!=c.worldMatchHistory.rend();++it) {
        if (it->season<c.currentSeason-1) break;
        if (it->season==c.currentSeason && it->week<c.currentWeek-1 && it->competition!="Amistoso") break;
        if (!involves(*it,t)) continue;
        if (skipLeagueWeek && it->season==c.currentSeason && it->week==skipLeagueWeek &&
            it->competition=="Liga") continue;
        Date date;
        if (!parseDate(it->playedDate,date)) continue;
        const int days=ordinal(date)-ordinal(leagueDateAnchor(c));
        if (days < -8) break;
        if (days<=0) return days*dayMinutes+matchTime(*it);
    }
    return -freeSlot;
}

int protectedDay(const Career& c,int week,size_t index,size_t count,
                 const Team& home,const Team& away,int last) {
    const int time=kickoff(c.currentSeason,week,home.name);
    const int start=(week-c.currentWeek)*7-dayOfWeek(leagueDateAnchor(c));
    int day=leagueWeekday(c.currentSeason,week,index,count);
    if (domestic::busy(c,home,week) || domestic::busy(c,away,week))
        last=std::max(last,(start+3)*dayMinutes+cupKickoff);
    if (week==season_cup::nextWeek(c) &&
        (season_cup::inRound(c,&home) || season_cup::inRound(c,&away))) {
        last=std::max(last,(start+season_cup::weekday(c))*dayMinutes+cupKickoff);
    }
    while (day<7 && (start+day)*dayMinutes+time-last<minimumRest) ++day;
    return day;
}
} // namespace

int matchTime(const WorldMatchRecord& match) {
    if (match.competition==domestic::superName) return domestic::superKickoff;
    if (match.competition=="Liga") return kickoff(match.season,match.week,match.homeTeam);
    if (match.competition=="Amistoso") return kickoff(match.season,-match.round,match.homeTeam);
    return cupKickoff;
}

int elapsedMinutes(const Career& c,const Team& t,int time) {
    return time-lastStart(c,t,0);
}

int leagueMatchDay(const Career& c,int week,size_t index,size_t count,
                   const Team& home,const Team& away) {
    if (index>=count || week<1) return 0;
    if (week==c.currentWeek) {
        if (const auto* m=leagueResult(c,week,home,away)) {
            Date d;
            if (parseDate(m->playedDate,d)) return dayOfWeek(d);
        }
    }
    int last=std::max(lastStart(c,home,week),lastStart(c,away,week));
    // Para la vista anticipada basta examinar la jornada previa. Un aplazamiento
    // por la liga anterior llega a más tardar al jueves, a salvo del lunes siguiente.
    if (week>c.currentWeek && week<=static_cast<int>(c.schedule.size()) && home.division==c.activeDivision) {
        const auto& prev=c.schedule[week-2];
        for (size_t i=0;i<prev.size();++i) {
            auto* a=c.getActiveTeamAt(prev[i].first);
            auto* b=c.getActiveTeamAt(prev[i].second);
            if (!a || !b || (a!=&home && b!=&home && a!=&away && b!=&away)) continue;
            if (week==c.currentWeek+1 && leagueResult(c,week-1,*a,*b)) continue;
            int day=protectedDay(c,week-1,i,prev.size(),*a,*b,-freeSlot);
            if (week==c.currentWeek+1) {
                day=std::max(day,dayOfWeek(leagueDateAnchor(c)));
                const int before=std::max(lastStart(c,*a,week-1),lastStart(c,*b,week-1));
                day=std::max(day,protectedDay(c,week-1,i,prev.size(),*a,*b,before));
            }
            const int delta=(week-1-c.currentWeek)*7+day-dayOfWeek(leagueDateAnchor(c));
            last=std::max(last,delta*dayMinutes+kickoff(c.currentSeason,week-1,a->name));
        }
    }
    return protectedDay(c,week,index,count,home,away,last);
}

bool advanceDay(Career& c) {
    if (!advanceOneDay(c.currentDate)) return false;
    c.currentDay=dayOfWeek(c.currentDate);
    recoverDay(c);
    club_management::closeMonth(c);
    if (season_cup::today(c)) season_cup::completeDraw(c);
    return true;
}

MatchRotation::MatchRotation(const Career& c,Team& t,int time) : team(t), original(t.rotationPolicy) {
    if (&t==c.myTeam || c.isHumanControlledTeam(t) || isPreseason(c)) return;
    const int since=elapsedMinutes(c,t,time);
    const int until=(7*(season_cup::nextWeek(c)-c.currentWeek)+season_cup::weekday(c)-
                     dayOfWeek(c.currentDate))*dayMinutes+cupKickoff-time;
    const int toWednesday=(3-dayOfWeek(c.currentDate))*dayMinutes+cupKickoff-time;
    if ((toWednesday>0 && domestic::busy(c,t,c.currentWeek)) || since<=4*dayMinutes || (until>0 && until<=4*dayMinutes && season_cup::inRound(c,&t)))
        t.rotationPolicy="Rotacion";
}

MatchRotation::~MatchRotation() {
    team.rotationPolicy=original;
}
} // namespace footballito_calendar
