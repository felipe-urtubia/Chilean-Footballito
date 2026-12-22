#include "career/club_management.h"
#include "career/league_fixture_dates.h"
#include "career/season_cup.h"
#include "competition/competition.h"
#include "transfers/negotiation_system.h"
#include "utils/utils.h"
#include <algorithm>
#include <iomanip>
#include <set>
#include <sstream>

using namespace std;
namespace club_management {
namespace {
int managerId(const Career& c) { return max(0,c.activeHumanManagerIndex); }
Coach& profile(Career& c) { return c.management.coaches[managerId(c)]; }
ServiceResult fail(const string& text) { return {false,{text}}; }
ServiceResult success(Career& c,const string& text) {
    c.addInboxItem(text);
    return {true,{text}};
}
string fixtureKey(const Career& c,const string& rival) {
    return to_string(c.currentSeason)+"-"+to_string(dateKey(c))+" "+c.myTeam->name+" / "+rival;
}
const Team* pressOpponent(const Career& c) {
    if (footballito_calendar::canPlayManagedMatchToday(c))
        return footballito_calendar::nextManagedFixture(c).opponent;
    return nullptr;
}
const WorldMatchRecord* lastMatch(const Career& c) {
    if (!c.myTeam) return nullptr;
    for (auto it=c.worldMatchHistory.rbegin();it!=c.worldMatchHistory.rend();++it)
        if (it->homeTeam==c.myTeam->name || it->awayTeam==c.myTeam->name) return &*it;
    return nullptr;
}
PressOutcome outcomeFromMatch(const Career& c,const WorldMatchRecord& m) {
    if (!c.myTeam) return PressOutcome::Unknown;
    const bool home=m.homeTeam==c.myTeam->name;
    const int lead=(m.homeGoals-m.awayGoals)*(home?1:-1);
    if (lead>0) return PressOutcome::Victory;
    if (lead<0) return PressOutcome::Defeat;

    // En una eliminatoria el marcador puede quedar empatado y el veredicto
    // conservar al ganador de la tanda o de una incomparecencia.
    const size_t separator=m.verdict.find(" · ");
    if (m.verdict.rfind("Penales",0)==0 && separator!=string::npos) {
        const string winner=m.verdict.substr(separator+3);
        if (winner==c.myTeam->name) return PressOutcome::Victory;
        const string opponent=home?m.awayTeam:m.homeTeam;
        if (winner==opponent) return PressOutcome::Defeat;
    }
    if (m.verdict.rfind("Victoria local",0)==0)
        return home ? PressOutcome::Victory : PressOutcome::Defeat;
    if (m.verdict.rfind("Victoria visitante",0)==0)
        return home ? PressOutcome::Defeat : PressOutcome::Victory;
    return PressOutcome::Draw;
}
string pressKey(const Career& c,bool post) {
    if (!c.myTeam) return {};
    if (!post) {
        const auto* rival=pressOpponent(c);
        if (!rival) return {};
        return fixtureKey(c,rival->name)+((season_cup::opponentToday(c) || domestic::opponentToday(c))?" Copa":"");
    }
    const auto* m=lastMatch(c);
    if (!m) return {};
    footballito_calendar::Date date;
    char slash1,slash2;
    istringstream input(m->playedDate);
    if (!(input>>date.day>>slash1>>date.month>>slash2>>date.year) || slash1!='/' || slash2!='/') return {};
    const auto key=to_string(m->season)+"-"+to_string(date.year*10000+date.month*100+date.day)+
        " "+c.myTeam->name+" / "+(m->homeTeam==c.myTeam->name ? m->awayTeam : m->homeTeam)+" "+m->competition;
    const auto today=[&] {return date.year==c.currentDate.year && date.month==c.currentDate.month && date.day==c.currentDate.day;};
    // Conservar la rueda de prensa al día siguiente si se usó el avance automático.
    if (today() || ((m->competition=="Copa" || m->competition=="Copa Chile" || m->competition==domestic::superName || m->competition==domestic::leagueName) && footballito_calendar::advanceOneDay(date) && today())) return key;
    return {};
}
int baseCapacity(const Team& t) {
    // El registro de sedes identifica el recinto, no su aforo. Escala de la simulación.
    return 1000+clamp(t.clubPrestige,1,99)*100+clamp(t.fanBase,1,99)*150;
}
void gain(Career& c,int amount) {
    auto& p=profile(c);
    const int prior=availablePoints(p);
    p.xp+=amount;
    if (availablePoints(p)>prior) c.addInboxItem("Nuevo punto de entrenador. Asígnalo en Directiva > Gestión > Entrenador.");
}
}

int dateKey(const Career& c) { return c.currentDate.year*10000+c.currentDate.month*100+c.currentDate.day; }

const Coach& coach(const Career& c) {
    static const Coach empty;
    const auto it=c.management.coaches.find(managerId(c));
    return it==c.management.coaches.end() ? empty : it->second;
}
const Club& club(const Career& c,const Team& t) {
    static const Club empty;
    const auto it=c.management.clubs.find(t.name);
    return it==c.management.clubs.end() ? empty : it->second;
}
const Relationship& relationship(const Career& c,const Player& p) {
    static const Relationship empty;
    if (!c.myTeam) return empty;
    const auto& all=coach(c).relationships;
    const auto it=all.find({c.myTeam->name,p.name});
    return it==all.end() ? empty : it->second;
}
int availablePoints(const Coach& p) {
    return max(0,min(15,p.xp/50)-p.skills[0]-p.skills[1]-p.skills[2]);
}
ServiceResult improve(Career& c,int skill) {
    if (!c.myTeam || skill<0 || skill>2) return fail("Selecciona una habilidad.");
    if (!availablePoints(coach(c))) return fail("Necesitas un punto de entrenador.");
    auto& p=profile(c);
    if (p.skills[skill]>=5) return fail("Esta habilidad ya está al máximo.");
    static const string names[]={"Táctica","Liderazgo","Preparación física"};
    ++p.skills[skill];
    return success(c,names[skill]+" sube a nivel "+to_string(p.skills[skill])+" de 5.");
}

Gate estimate(const Career& c,const Team& home,const Team* away,int previewPrice) {
    const auto& ground=club(c,home).ground;
    const int pricing=previewPrice>=0 && previewPrice<=2 ? previewPrice : ground.pricing;
    const int base=ground.baseCapacity ? ground.baseCapacity : baseCapacity(home);
    const int capacity=base+2500*(clamp(home.stadiumLevel,1,5)-1);
    const bool derby=away && (home.primaryRival==away->name || away->primaryRival==home.name);
    const int demand=clamp(38+home.fanBase/3+home.morale/5+
        (away ? away->clubPrestige/9 : 6)+(derby ? 22 : 0)-(pricing-1)*16,20,100);
    const int attendance=capacity*demand/100;
    const int price=12+pricing*6;
    return {capacity,attendance,price,static_cast<long long>(attendance)*price};
}
ServiceResult configureStadium(Career& c,string name,int pricing) {
    if (!c.myTeam || pricing<0 || pricing>2) return fail("Elige una tarifa válida.");
    name=trim(name);
    if (name.size()>96 || name.find_first_of("\r\n\t")!=string::npos) return fail("Nombre de estadio no válido.");
    auto& ground=c.management.clubs[c.myTeam->name].ground;
    if (!ground.baseCapacity) ground.baseCapacity=baseCapacity(*c.myTeam);
    ground.name=name;
    ground.pricing=pricing;
    return success(c,"Estadio actualizado. La tarifa se aplicará en el siguiente partido de liga en casa.");
}

ServiceResult talk(Career& c,int index,Topic topic) {
    if (!c.myTeam || index<0 || index>=static_cast<int>(c.myTeam->players.size())) return fail("Elige un jugador del plantel.");
    auto& t=*c.myTeam;
    auto& p=t.players[index];
    const auto& previous=relationship(c,p);
    if (previous.lastTalk==dateKey(c)) return fail("Ya hablaste con "+p.name+" hoy.");
    if (topic==Topic::Promise && previous.remaining) return fail("Todavía hay una promesa pendiente.");
    if (topic==Topic::Promise && (p.injured || p.matchesSuspended>0))
        return fail("Espera a que el jugador vuelva a estar disponible.");
    auto& rel=profile(c).relationships[{t.name,p.name}];
    const int bonus=coach(c).skills[1];
    string response;
    int trust=0,happiness=0;
    if (topic==Topic::Promise) {
        rel.remaining=3;
        rel.starts=0;
        rel.request=false;
        trust=4;
        happiness=3;
        response="Me quedo con tu palabra. Espero ser titular en dos de los próximos tres partidos oficiales disponibles.";
    } else if (topic==Topic::Compete) {
        trust=p.professionalism>=60 ? 2 : -2;
        happiness=rel.request ? -2 : 0;
        rel.request=false;
        rel.benched=0;
        response=p.professionalism>=60 ? "Voy a pelear el puesto en los entrenamientos." : "Esperaba una oportunidad, pero entiendo tu decisión.";
    } else {
        const auto result=talkToPlayerService(c,p.name);
        if (!result.ok) return result;
        trust=2;
        response=rel.request ? "Gracias por escucharme. Sigo esperando una oportunidad en el once." :
            "Gracias por la charla. Voy a seguir trabajando.";
    }
    rel.lastTalk=dateKey(c);
    rel.trust=clamp(rel.trust+trust+bonus,0,100);
    p.happiness=clamp(p.happiness+happiness+bonus/2,1,99);
    return success(c,p.name+" · "+response);
}

bool pressAvailable(const Career& c,bool post) {
    const auto key=pressKey(c,post);
    return !key.empty() && key!=(post ? coach(c).after : coach(c).before);
}
PressOutcome pressOutcome(const Career& c) {
    const auto* m=lastMatch(c);
    if (!m || !c.myTeam) return PressOutcome::Unknown;
    return outcomeFromMatch(c,*m);
}
ServiceResult press(Career& c,bool post,Answer answer) {
    if (!pressAvailable(c,post)) return fail("No hay una conferencia pendiente.");
    auto& t=*c.myTeam;
    auto& dt=profile(c);
    (post ? dt.after : dt.before)=pressKey(c,post);
    int morale=0,confidence=0,stress=0;
    string quote;
    if (!post) {
        const auto* rival=pressOpponent(c);
        if (answer==Answer::Confidence) {
            quote="Confío en este plantel. Vamos a buscar el triunfo.";
            morale=3; stress=3;
        } else if (answer==Answer::Caution) {
            quote="Respetamos al rival. Vamos paso a paso.";
            stress=-5; morale=1;
        } else {
            quote="Hoy tenemos que demostrar de qué somos capaces.";
            confidence=2; stress=5; morale=t.morale<45 ? -2 : 2;
        }
        quote="Previa ante "+rival->name+" · "+quote;
    } else {
        const auto& m=*lastMatch(c);
        const bool home=m.homeTeam==t.name;
        const PressOutcome outcome=outcomeFromMatch(c,m);
        if (outcome==PressOutcome::Victory) {
            if (answer==Answer::Confidence) {
                quote="El plan funcionó y el vestuario respondió. Disfrutamos la victoria sin perder el foco.";
                morale=3; confidence=2; stress=-2;
            } else if (answer==Answer::Caution) {
                quote="Ganamos, pero todavía podemos controlar mejor los momentos del partido.";
                morale=2; confidence=1; stress=-1;
            } else {
                quote="Los tres puntos son importantes, pero exigiré más para seguir creciendo.";
                morale=1; confidence=3; stress=2;
            }
        } else if (outcome==PressOutcome::Draw) {
            if (answer==Answer::Confidence) {
                quote="El equipo compitió hasta el final y rescataremos lo positivo de este punto.";
                morale=2; confidence=1; stress=-1;
            } else if (answer==Answer::Caution) {
                quote="Asumo la responsabilidad: nos faltó precisión para llevarnos la victoria.";
                morale=1; confidence=2; stress=1;
            } else {
                quote="El empate no basta. Tenemos que ser más valientes en el último tercio.";
                morale=-1; confidence=2; stress=3;
            }
        } else if (answer==Answer::Confidence) {
            quote="Respaldo a mis jugadores. Esta derrota no define nuestro trabajo y reaccionaremos juntos.";
            morale=2; confidence=-1; stress=1;
        } else if (answer==Answer::Caution) {
            quote="Asumo la responsabilidad del resultado y protegeré al vestuario mientras corregimos.";
            morale=1; confidence=1; stress=2;
        } else {
            quote="No estuvimos a la altura. Exigiré una respuesta inmediata en el próximo partido.";
            morale=-2; confidence=3; stress=-1;
        }
        const string label=outcome==PressOutcome::Victory ? "Victoria" :
                           outcome==PressOutcome::Draw ? "Empate" : "Derrota";
        quote="Tras la "+label+" "+to_string(m.homeGoals)+"-"+to_string(m.awayGoals)+" ante "+
            (home ? m.awayTeam : m.homeTeam)+" · "+quote;
        if (m.verdict.rfind("Penales",0)==0 || m.verdict.find("incomparecencia")!=string::npos)
            quote += " Veredicto oficial: " + m.verdict + ".";
    }
    const int roleRisks=promisesAtRisk(t,c.currentWeek);
    int expiringContracts=0;
    for (const auto& player : t.players) {
        if (player.contractWeeks>0 && player.contractWeeks<=12) ++expiringContracts;
    }
    if (post && roleRisks>0) {
        quote += " Tema adicional: revisaremos la rotacion y los minutos prometidos ("+
            to_string(roleRisks)+" en riesgo).";
    } else if (expiringContracts>0) {
        quote += " Tema adicional: las renovaciones se evaluaran internamente con el grupo.";
    } else if (!post) {
        quote += " Tambien cuidaremos la carga fisica para llegar frescos al partido.";
    }

    t.morale=clamp(t.morale+morale,1,99);
    c.boardConfidence=clamp(c.boardConfidence+confidence,0,100);
    c.managerStress.stressLevel=clamp(c.managerStress.stressLevel+stress,0,100);
    c.addNews("[Prensa] "+c.managerName+" · "+quote);
    return success(c,quote+" Moral "+to_string(t.morale)+" · Directiva "+to_string(c.boardConfidence)+
        " · Estrés "+to_string(c.managerStress.stressLevel)+".");
}

namespace {
void evaluateSquad(Career& c,const vector<int>& xi) {
    if (xi.empty()) return;
    Team& t=*c.myTeam;
    for (int i=0;i<static_cast<int>(t.players.size());++i) {
        auto& p=t.players[i];
        const bool starter=find(xi.begin(),xi.end(),i)!=xi.end();
        if (!starter && (p.injured || p.matchesSuspended>0)) continue;
        auto& r=profile(c).relationships[{t.name,p.name}];
        if (starter) { r.benched=0; r.request=false; }
        else ++r.benched;
        if (r.remaining>0) {
            if (starter) ++r.starts;
            --r.remaining;
            if (r.starts>=2 || !r.remaining) {
                const bool kept=r.starts>=2;
                r.remaining=0;
                r.benched=0;
                if (kept) ++r.fulfilled; else ++r.broken;
                r.trust=clamp(r.trust+(kept?12:-15),0,100);
                p.happiness=clamp(p.happiness+(kept?5:-8),1,99);
                c.addInboxItem("[Vestuario] "+p.name+(kept ? " agradece las dos titularidades." : " reclama por la promesa incumplida."));
            }
        } else if (!r.request && r.benched>=3 && (p.desiredStarts>=8 || p.happiness<50 || p.ambition>=70)) {
            r.request=true;
            c.addInboxItem("[Vestuario] "+p.name+" pide ser titular. Responde en Plantilla > Hablar.");
        }
    }
}
int score(const Candidate& p,int category) {
    if (category==1) return p.points*10+p.difference;
    if (category==2) return 5*p.cleanSheets+p.saves+2*p.figures;
    return 5*p.goals+3*p.assists+4*p.figures+2*p.cleanSheets+p.games;
}
string amount(int n,const char* singular,const char* plural) {
    return to_string(n)+" "+(n==1 ? singular : plural);
}
string merit(const Candidate& p,int category) {
    if (category==1) return to_string(p.points)+" pts · "+to_string(p.games)+" PJ · DG "+to_string(p.difference);
    if (category==2) return amount(p.saves,"atajada","atajadas")+" · "+amount(p.cleanSheets,"valla invicta","vallas invictas");
    return amount(p.goals,"gol","goles")+" · "+to_string(p.assists)+" asist. · "+amount(p.figures,"figura","figuras");
}
void nominate(Career& c,const Team& t,const vector<int>& xi,const MatchResult& result,int gf,int ga) {
    auto& nominees=c.management.nominees;
    const bool human=c.myTeam && t.name==c.myTeam->name;
    const string dt=human ? c.managerName : t.headCoachName.empty() ? "DT de "+t.name : t.headCoachName;
    auto& manager=nominees[{t.name,"DT/"+dt}];
    manager.division=t.division; manager.club=t.name; manager.name=dt; manager.coach=true;
    ++manager.games;
    manager.points+=gf>ga?3:gf==ga?1:0;
    manager.difference+=gf-ga;
    set<int> played(xi.begin(),xi.end());
    for (const auto& e:result.timeline.events)
        if (e.teamName==t.name && e.type==MatchEventType::Substitution && e.playerInIndex>=0) played.insert(e.playerInIndex);
    for (int i:played) {
        if (i<0 || i>=static_cast<int>(t.players.size())) continue;
        const auto& p=t.players[i];
        auto& person=nominees[{t.name,"P/"+p.name}];
        person.division=t.division; person.club=t.name; person.name=p.name;
        person.keeper=normalizePosition(p.position)=="ARQ";
        person.youth=p.age>0 && p.age<=21;
        ++person.games;
        if (person.keeper && ga==0) ++person.cleanSheets;
        if (p.name==result.report.playerOfTheMatch) ++person.figures;
        for (const auto& e:result.timeline.events) {
            if (e.teamName!=t.name) continue;
            if (e.type==MatchEventType::Goal) {
                if (e.shooterIndex==i) ++person.goals;
                if (e.assisterIndex==i) ++person.assists;
            }
            if (e.type==MatchEventType::Save && e.playerName==p.name) ++person.saves;
        }
    }
}
}

void closeMonth(Career& c) {
    auto& state=c.management;
    const int month=dateKey(c)/100;
    if (state.period==month) return;
    map<pair<string,int>,const Candidate*> winners;
    for (const auto& entry:state.nominees) {
        const auto& p=entry.second;
        for (int k=0;k<4;++k) {
            if ((k==1)!=p.coach || (k==2 && !p.keeper) || (k==3 && !p.youth)) continue;
            auto& best=winners[{p.division,k}];
            if (!best || score(p,k)>score(*best,k)) best=&p;
        }
    }
    string news;
    static const string labels[]={"Jugador","Entrenador","Arquero","Juvenil"};
    for (const auto& entry:winners) {
        const auto& p=*entry.second;
        int k=entry.first.second;
        state.awards.push_back({state.period,k,p.division,p.club,p.name,merit(p,k)});
        if (p.division==c.activeDivision) {
            if (!news.empty()) news+=" · ";
            news+=labels[k]+" "+p.name+" ("+p.club+")";
        }
    }
    if (!news.empty()) {
        const string line="[Premios "+to_string(state.period%100)+"/"+to_string(state.period/100)+"] "+news;
        c.addNews(line);
        c.addInboxItem(line);
    }
    state.nominees.clear();
    state.period=month;
}

void champion(Career& c,const string& team,const string& competition) {
    if (team.empty()) return;
    auto& titles=c.management.clubs[team].titles;
    const string title="T"+to_string(c.currentSeason)+" · "+competition;
    if (find(titles.begin(),titles.end(),title)!=titles.end()) return;
    titles.push_back(title);
    if (c.myTeam && c.myTeam->name==team) gain(c,25);
}

void record(Career& c,const Team& home,const Team& away,const MatchResult& result,const WorldMatchRecord& world) {
    if (world.competition=="Amistoso") return;
    closeMonth(c);
    if (world.competition=="Liga") {
        auto& ground=c.management.clubs[home.name].ground;
        const auto gate=estimate(c,home,&away);
        if (!ground.baseCapacity) ground.baseCapacity=baseCapacity(home);
        if (ground.season!=c.currentSeason || ground.week!=c.currentWeek) ground.pending=0;
        ground.season=c.currentSeason;
        ground.week=c.currentWeek;
        ground.attendance=gate.attendance;
        ground.capacity=gate.capacity;
        ground.revenue=gate.income;
        // Solo la división activa pasa por la liquidación semanal de taquilla.
        if (home.division==c.activeDivision) ground.pending+=gate.income;
        ground.date=world.playedDate;
        ground.opponent=away.name;
        nominate(c,home,result.homeStarters,result,result.homeGoals,result.awayGoals);
        nominate(c,away,result.awayStarters,result,result.awayGoals,result.homeGoals);
    }
    for (const auto& e:result.timeline.events) {
        if (e.type==MatchEventType::Goal && !e.playerName.empty() && (e.teamName==home.name || e.teamName==away.name))
            ++c.management.clubs[e.teamName].scorers[e.playerName];
    }
    if (!c.myTeam) return;
    const bool local=home.name==c.myTeam->name;
    if (!local && away.name!=c.myTeam->name) return;
    const int lead=(result.homeGoals-result.awayGoals)*(local?1:-1);
    gain(c,lead>0?15:lead==0?10:6);
    evaluateSquad(c,local?result.homeStarters:result.awayStarters);
}

vector<string> history(const Career& c) {
    if (!c.myTeam) return {};
    const auto& t=*c.myTeam;
    const auto& data=club(c,t);
    string record;
    int largest=0,played=0,streak=0,best=0,wins=0,goals=0;
    for (const auto& game:c.worldMatchHistory) {
        if (game.competition=="Amistoso") continue;
        const bool local=game.homeTeam==t.name;
        if (!local && game.awayTeam!=t.name) continue;
        int gf=local?game.homeGoals:game.awayGoals;
        int ga=local?game.awayGoals:game.homeGoals;
        ++played; goals+=gf;
        if (gf>ga) ++wins;
        streak=gf>=ga ? streak+1 : 0;
        best=max(best,streak);
        if (gf-ga>largest) {
            largest=gf-ga;
            record=to_string(gf)+"-"+to_string(ga)+" ante "+(local?game.awayTeam:game.homeTeam)+" · "+game.playedDate;
        }
    }
    vector<string> rows={amount(played,"partido oficial","partidos oficiales")+" · "+amount(wins,"victoria","victorias")+" · "+amount(goals,"gol","goles"),
        "Mayor victoria · "+(record.empty()?string("Sin victorias"):record),
        "Mejor racha invicta · "+amount(best,"partido","partidos")};
    set<string> titles(data.titles.begin(),data.titles.end());
    for (const auto& h:c.history) if (h.champion==t.name)
        titles.insert("T"+to_string(h.season)+" · "+divisionDisplay(h.division));
    if (t.name==c.cupChampion) titles.insert("T"+to_string(c.currentSeason)+" · "+season_cup::label(c));
    rows.push_back("Títulos · "+to_string(titles.size()));
    for (const auto& title:titles) rows.push_back(title);
    rows.push_back("Goleadores históricos · Liga y Copa");
    vector<pair<string,int>> ranked(data.scorers.begin(),data.scorers.end());
    sort(ranked.begin(),ranked.end(),[](const auto& a,const auto& b) {return a.second!=b.second ? a.second>b.second : a.first<b.first;});
    for (const auto& p:ranked) rows.push_back(p.first+" · "+amount(p.second,"gol","goles"));
    if (ranked.empty()) rows.push_back("Aún no hay goles individuales registrados.");
    return rows;
}

// Sección opcional en los guardados. Cada fila es autocontenida y conserva
// nombres con espacios, comillas, tildes o separadores de otros bloques.
vector<string> saveRows(const State& state) {
    vector<string> rows;
    const auto write=[&](const auto&... fields) {
        ostringstream line;
        ((line<<fields<<' '),...);
        rows.push_back(line.str());
    };
    if (state.period) write('M',state.period);
    for (const auto& [id,p]:state.coaches) {
        write('D',id,p.xp,p.skills[0],p.skills[1],p.skills[2],quoted(p.before),quoted(p.after));
        for (const auto& [key,r]:p.relationships)
            write('R',id,quoted(key.first),quoted(key.second),r.trust,r.lastTalk,r.benched,r.request,
                  r.remaining,r.starts,r.fulfilled,r.broken);
    }
    for (const auto& [team,data]:state.clubs) {
        const auto& g=data.ground;
        write('E',quoted(team),quoted(g.name),g.baseCapacity,g.pricing,g.attendance,g.capacity,
              g.season,g.week,g.revenue,g.pending,quoted(g.date),quoted(g.opponent));
        for (const auto& [name,total]:data.scorers) write('G',quoted(team),quoted(name),total);
        for (const string& title:data.titles) write('T',quoted(team),quoted(title));
    }
    for (const auto& entry:state.nominees) {
        const auto& n=entry.second;
        write('N',quoted(n.division),quoted(n.club),quoted(n.name),n.games,n.goals,n.assists,n.saves,
              n.cleanSheets,n.points,n.difference,n.figures,n.coach,n.keeper,n.youth);
    }
    for (const auto& a:state.awards) write('A',a.period,a.category,quoted(a.division),quoted(a.club),quoted(a.name),quoted(a.reason));
    return rows;
}

bool readRow(State& s,const string& row) {
    istringstream line(row);
    char tag=0;
    int id=0;
    string team,name;
    if (!(line>>tag)) return false;
    switch (tag) {
        case 'M': return bool(line>>s.period);
        case 'D': {
            if (!(line>>id) || id<0) return false;
            auto& p=s.coaches[id];
            if (!(line>>p.xp>>p.skills[0]>>p.skills[1]>>p.skills[2]>>quoted(p.before)>>quoted(p.after))) return false;
            return p.xp>=0 && p.xp<=100000000 && all_of(p.skills.begin(),p.skills.end(),[](int n){return n>=0 && n<=5;});
        }
        case 'R': {
            if (!(line>>id>>quoted(team)>>quoted(name)) || id<0) return false;
            auto& r=s.coaches[id].relationships[{team,name}];
            return bool(line>>r.trust>>r.lastTalk>>r.benched>>r.request>>r.remaining>>r.starts>>r.fulfilled>>r.broken)
                && r.remaining>=0 && r.remaining<=3 && r.trust>=0 && r.trust<=100;
        }
        case 'E': {
            if (!(line>>quoted(team))) return false;
            auto& g=s.clubs[team].ground;
            return bool(line>>quoted(g.name)>>g.baseCapacity>>g.pricing>>g.attendance>>g.capacity
                         >>g.season>>g.week>>g.revenue>>g.pending>>quoted(g.date)>>quoted(g.opponent)) &&
                   g.baseCapacity>=0 && g.baseCapacity<=200000 && g.pricing>=0 && g.pricing<=2 &&
                   g.pending>=0 && g.pending<=1000000000LL;
        }
        case 'G': {
            if (!(line>>quoted(team)>>quoted(name)>>id) || id<0) return false;
            s.clubs[team].scorers[name]=id;
            return true;
        }
        case 'T': {
            if (!(line>>quoted(team)>>quoted(name))) return false;
            s.clubs[team].titles.push_back(name);
            return true;
        }
        case 'N': {
            Candidate n;
            if (!(line>>quoted(n.division)>>quoted(n.club)>>quoted(n.name)>>n.games>>n.goals>>n.assists>>n.saves
                    >>n.cleanSheets>>n.points>>n.difference>>n.figures>>n.coach>>n.keeper>>n.youth)) return false;
            s.nominees[{n.club,(n.coach?"DT/":"P/")+n.name}]=n;
            return true;
        }
        case 'A': {
            Award a;
            if (!(line>>a.period>>a.category>>quoted(a.division)>>quoted(a.club)>>quoted(a.name)>>quoted(a.reason)) ||
                a.category<0 || a.category>3) return false;
            s.awards.push_back(a);
            return true;
        }
        default: return false;
    }
}

} // namespace club_management
