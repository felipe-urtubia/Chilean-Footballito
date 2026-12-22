#pragma once
#include "career/club_management.h"
#include "career/league_fixture_dates.h"
#include "career/season_cup.h"
#include "career/career_reports.h"
#include "utils/utils.h"
#include <commctrl.h>
#include "gui/gui_internal.h"
#include "gui/gui_dialogs.h"
#include "footballito_match_modern_1454q5.h"
#include <algorithm>
#include <array>

namespace club_window {
namespace cm = club_management;
namespace ui = footballito_match_modern_1454q5;
using std::string;
using std::to_string;
using std::vector;
using gui_win32::utf8ToWide;
using gui_win32::wideToUtf8;

enum Tab { Press, Squad, History, Awards, Stadium, Coach };
enum Action {
    Close=10, Previous, Next, Staff, Apply, Upgrade, Reply=20, Private=30,
    Pricing=40, Skill=50, Pick=100
};
struct Button { RECT box; int id; };
struct Window {
    Career& career;
    int tab=Press;
    int selected=0, page=0, pages=1, price=1;
    bool conference=false, post=false, changed=false, answered=false, confirm=false;
    HWND edit=nullptr;
    string notice;
    vector<Button> buttons;
    vector<int> order;
    HFONT body=nullptr, small=nullptr, title=nullptr;
    explicit Window(Career& c):career(c) {
        if (!c.myTeam) return;
        price=cm::club(c,*c.myTeam).ground.pricing;
        post=cm::pressAvailable(c,true);
        for (int i=0;i<static_cast<int>(c.myTeam->players.size());++i) order.push_back(i);
        std::stable_sort(order.begin(),order.end(),[&](int a,int b){
            const auto priority=[&](int i){
                const auto& r=cm::relationship(c,c.myTeam->players[i]);
                return r.request?2:r.remaining?1:0;
            };
            return priority(a)>priority(b);
        });
        if (!order.empty()) selected=order.front();
    }
    void focusPlayer(int i) {
        const auto it=std::find(order.begin(),order.end(),i);
        if (it!=order.end()) {selected=i; page=static_cast<int>(it-order.begin())/8;}
    }
    void result(const ServiceResult& action) {
        changed|=action.ok;
        notice=action.messages.empty()?"":action.messages.back();
    }
};

inline void draw(Window& v,HDC dc) {
    Career& c=v.career;
    const Team& team=*c.myTeam;
    const auto& dt=cm::coach(c);
    const auto& ground=cm::club(c,team).ground;
    v.buttons.clear();
    const auto text=[&](RECT r,const string& s,COLORREF col,HFONT face,UINT align=DT_LEFT,bool wrap=false){
        ui::label(dc,r,utf8ToWide(s),face,col,align,wrap);
    };
    const auto mint=RGB(94,232,188);
    const auto box=[&](RECT r){ui::panel(dc,r,ui::panelColor(),ui::borderColor(),12);};
    const auto button=[&](RECT r,int id,const string& caption,bool selected=false,bool enabled=true) {
        if (enabled) v.buttons.push_back({r,id});
        ui::panel(dc,r,selected?RGB(12,81,68):enabled?RGB(19,53,72):RGB(12,33,45),
                  selected?mint:enabled?RGB(54,105,129):ui::borderColor(),8);
        text({r.left+5,r.top,r.right-5,r.bottom},caption,enabled?ui::white():ui::muted(),v.body,DT_CENTER);
    };
    auto tile=[&](int i,const string& label,const string& value,COLORREF col) {
        int x=24+i*320;
        box({x,126,x+309,205});
        text({x+16,131,x+294,158},label,ui::muted(),v.small);
        text({x+16,158,x+294,196},value,col,v.title);
    };
    const auto line=[&](int y,const string& s,COLORREF color) {
        text({44,y,956,y+34},s,color,v.body);
    };
    ui::fill(dc,{0,0,1000,620},ui::background());
    text({24,10,735,46},v.conference?"Conferencia de prensa":"Gestión del club",ui::white(),v.title);
    text({24,46,779,72},team.name+"    ·    "+c.managerName+"    ·    "+
        to_string(c.currentDate.day)+"/"+to_string(c.currentDate.month)+"/"+to_string(c.currentDate.year),
        ui::muted(),v.small);
    button({789,18,974,60},Close,v.conference?(v.changed?"Continuar":"Omitir"):"Volver al club",true);
    if (!v.conference) {
        const char* tabs[]={"Prensa","Vestuario","Historia","Premios","Estadio","Entrenador"};
        for (int i=0;i<6;++i) button({24+160*i,78,174+160*i,114},i,tabs[i],i==v.tab);
    } else {
        string phase=v.post?"DESPUÉS DEL PARTIDO":"ANTES DEL PARTIDO";
        if (v.post) {
            const auto outcome=cm::pressOutcome(c);
            if (outcome==cm::PressOutcome::Victory) phase+="  ·  VICTORIA";
            else if (outcome==cm::PressOutcome::Draw) phase+="  ·  EMPATE";
            else if (outcome==cm::PressOutcome::Defeat) phase+="  ·  DERROTA";
        }
        text({24,78,960,112},phase,mint,v.body);
    }
    string hint;
    if (v.tab==Press) {
        tile(0,"Moral del equipo",to_string(team.morale)+" / 99",mint);
        tile(1,"Confianza de la directiva",to_string(c.boardConfidence)+" / 100",ui::white());
        tile(2,"Estrés del entrenador",to_string(c.managerStress.stressLevel)+" / 100",ui::gold());
        box({24,220,974,531});
        const bool after=v.conference?v.post:cm::pressAvailable(c,true);
        const bool available=cm::pressAvailable(c,after);
        const auto next=footballito_calendar::nextManagedFixture(c);
        string fixture;
        if (after) {
            for (auto it=c.worldMatchHistory.rbegin();it!=c.worldMatchHistory.rend();++it) {
                if (it->homeTeam!=team.name && it->awayTeam!=team.name) continue;
                const bool local=it->homeTeam==team.name;
                const int gf=local?it->homeGoals:it->awayGoals;
                const int ga=local?it->awayGoals:it->homeGoals;
                const auto outcome=cm::pressOutcome(c);
                const string result=outcome==cm::PressOutcome::Victory?"Victoria":
                    outcome==cm::PressOutcome::Defeat?"Derrota":"Empate";
                fixture=(it->competition.empty()?"Partido":it->competition)+" | "+result+" | "+team.name+"   "+to_string(gf)+" - "+to_string(ga)+"   "+
                        (local?it->awayTeam:it->homeTeam);
                if (it->verdict.rfind("Penales",0)==0)
                    fixture+="  ·  "+it->verdict;
                if (!it->stadiumName.empty() && it->stadiumName!="Sede neutral no registrada")
                    fixture+="  ·  Estadio: "+it->stadiumName;
                if (!it->weather.empty() && it->weather!="No disputado")
                    fixture+="  ·  Clima: "+it->weather;
                if (!it->playerOfMatch.empty())
                    fixture+="  ·  Figura: "+it->playerOfMatch;
                break;
            }
        } else if (available && (season_cup::opponentToday(c) || domestic::opponentToday(c))) {
            const auto* rival=season_cup::opponentToday(c);
            if (!rival) rival=domestic::opponentToday(c);
            if (rival) {
                fixture=(domestic::opponentToday(c) ? "Copa de la Liga" : season_cup::label(c))+" | Hoy ante "+rival->name;
                if (next.opponent==rival) {
                    const string venue=next.neutral ? "Sede neutral" :
                        cm::stadiumName(c,next.home?team:*next.opponent);
                    if (!venue.empty()) fixture+=" | Estadio: "+venue;
                }
            }
        } else if (next.opponent) {
            const string competition=next.superDay ? domestic::superName :
                next.leagueCup ? domestic::leagueName :
                next.cup ? season_cup::label(c) :
                next.friendlyDay ? "Amistoso" : "Liga";
            fixture=competition+" | Proximo rival | "+next.opponent->name+" | "+
                    footballito_calendar::fixtureDateLabel(c,next);
            const string venue=next.neutral ? "Sede neutral" :
                cm::stadiumName(c,next.home?team:*next.opponent);
            if (!venue.empty()) fixture+=" | Estadio: "+venue;
        }
        text({44,230,946,270},fixture.empty()?"Sin partido programado":fixture,
             mint,v.small,DT_LEFT,true);
        if (available) {
            text({44,274,946,323},after?"¿Cómo analiza el resultado?":"¿Qué espera del equipo hoy?",ui::white(),v.title);
            std::array<string,3> answers;
            std::array<string,3> impact;
            if (!after) {
                answers={"Confiar en el plantel","Respetar al rival","Exigir el triunfo"};
                impact={"Sube la moral, pero aumenta la presión del partido.",
                        "Reduce el estrés del entrenador y mantiene el foco.",
                        "La directiva valora la ambición; exige responder en la cancha."};
            } else {
                const auto outcome=cm::pressOutcome(c);
                if (outcome==cm::PressOutcome::Victory) {
                    answers={"Celebrar el triunfo","Mantener los pies en la tierra","Exigir más para crecer"};
                    impact={"Refuerza moral y confianza, y baja el estrés.",
                            "Mejora moral y confianza con una presión controlada.",
                            "Sube la confianza de la directiva, pero añade estrés."};
                } else if (outcome==cm::PressOutcome::Draw) {
                    answers={"Rescatar el punto","Asumir lo que faltó","Pedir una reacción"};
                    impact={"Protege la moral y reduce el estrés del vestuario.",
                            "Mejora la confianza de la directiva, con algo más de presión.",
                            "Exige respuesta: sube la confianza, pero puede bajar la moral."};
                } else {
                    answers={"Proteger al vestuario","Asumir la derrota","Exigir una respuesta"};
                    impact={"Protege la moral mientras la directiva pide reacción.",
                            "Asume la responsabilidad y mantiene unido al plantel.",
                            "Aumenta la confianza de la directiva y baja el estrés, pero golpea la moral."};
                }
            }
            for (int i=0;i<3;++i) {
                int x=44+i*308;
                button({x,347,x+293,398},Reply+i,answers[i]);
                text({x+8,412,x+282,502},impact[i],ui::muted(),v.body,DT_LEFT,true);
            }
        } else {
            line(285,v.answered?"Declaraciones publicadas":"No hay preguntas pendientes.",ui::white());
            int y=336;
            for (auto it=c.newsFeed.rbegin();it!=c.newsFeed.rend()&&y<486;++it)
                if (it->find("[Prensa]")!=string::npos) {
                    text({44,y,948,y+50},*it,ui::muted(),v.small,DT_LEFT,true);
                    y+=55;
                }
        }
        hint=v.conference?(v.answered?"Pulsa Continuar para volver al club.":"Elige una respuesta o pulsa Omitir para continuar."):
             "La prensa te espera el día del encuentro, antes y después de jugar.";
    } else if (v.tab==Squad) {
        box({24,126,361,532});
        box({376,126,974,532});
        v.pages=std::max(1,(static_cast<int>(v.order.size())+7)/8);
        for (int i=0;i<8 && v.page*8+i<static_cast<int>(v.order.size());++i) {
            int index=v.order[v.page*8+i], y=137+41*i;
            const auto& p=team.players[index];
            const auto& r=cm::relationship(c,p);
            button({34,y,351,y+36},Pick+index,(r.request?"Pide XI · ":r.remaining?"Promesa · ":"")+p.name,index==v.selected);
        }
        button({34,477,115,517},Previous,"‹",false,v.page>0);
        button({269,477,351,517},Next,"›",false,v.page+1<v.pages);
        text({115,477,269,517},to_string(v.page+1)+" / "+to_string(v.pages),ui::white(),v.small,DT_CENTER);
        if (!v.order.empty()) {
            const auto& p=team.players[v.selected];
            const auto& r=cm::relationship(c,p);
            text({396,142,958,183},p.name+"   ·   "+p.position,ui::white(),v.title);
            text({396,187,958,219},"Confianza "+to_string(r.trust)+" / 100    ·    Ánimo "+to_string(p.happiness)+
                "    ·    Apariciones "+to_string(p.matchesPlayed)+"    ·    Minutos "+to_string(p.minutesThisSeason)+
                "    ·    Titularidades "+to_string(p.startsThisSeason),mint,v.body);
            text({396,225,952,287},r.remaining?"Promesa en curso · "+to_string(r.starts)+" de 2 titularidades. "+
                (r.remaining==1?"Queda 1 partido disponible.":"Quedan "+to_string(r.remaining)+" partidos disponibles."):
                r.request?"«Necesito más minutos. ¿Me dará una oportunidad en el once?»":
                "Promesas cumplidas "+to_string(r.fulfilled)+"    ·    Incumplidas "+to_string(r.broken),
                r.request?ui::gold():ui::white(),v.body,DT_LEFT,true);
            const bool can=r.lastTalk!=cm::dateKey(c);
            button({396,296,953,342},Private,"Escuchar y animar",false,can);
            button({396,351,953,397},Private+1,"Prometer ser titular en 2 de los próximos 3 partidos",false,
                   can&&!r.remaining&&!p.injured&&p.matchesSuspended==0);
            button({396,406,953,452},Private+2,"Pedirle que compita por el puesto",false,can&&!r.remaining);
            text({396,460,953,521},can?"Los amistosos, las lesiones y las sanciones no cuentan para la promesa.":
                 "Ya hablaste con este jugador hoy.",ui::muted(),v.small,DT_LEFT,true);
        }
        hint="Las solicitudes de titularidad y las promesas pendientes aparecen primero al abrir el vestuario.";
    } else if (v.tab==History || v.tab==Awards) {
        const bool awards=v.tab==Awards;
        vector<string> rows;
        if (awards) {
            static const char* categories[]={"Jugador","Entrenador","Arquero","Juvenil"};
            for (auto it=c.management.awards.rbegin();it!=c.management.awards.rend();++it) {
                if (it->division!=c.activeDivision) continue;
                rows.push_back(to_string(it->period%100)+"/"+to_string(it->period/100)+"   ·   "+categories[it->category]+
                    "   ·   "+it->name+"   ·   "+it->club+"   ·   "+it->reason);
            }
            if (rows.empty()) rows.push_back("Los primeros ganadores se anuncian al cerrar un mes con partidos de liga.");
        } else rows=cm::history(c);
        box({24,126,974,532});
        line(136,awards?"Premios mensuales · "+divisionDisplay(c.activeDivision):"Historia de "+team.name,mint);
        v.pages=std::max(1,(static_cast<int>(rows.size())+7)/8);
        v.page=std::min(v.page,v.pages-1);
        for (int i=0;i<8 && v.page*8+i<static_cast<int>(rows.size());++i) {
            const int y=178+36*i;
            if (i%2==0) ui::fill(dc,{36,y,960,y+34},RGB(16,45,60));
            const auto& row=rows[v.page*8+i];
            line(y,row,
                 row.find("Títulos")==0 || row.find("Goleadores")==0 ? ui::gold():ui::white());
        }
        button({44,477,204,516},Previous,"‹ Anterior",false,v.page>0);
        text({204,477,795,516},to_string(v.page+1)+" / "+to_string(v.pages),ui::white(),v.body,DT_CENTER);
        button({795,477,954,516},Next,"Siguiente ›",false,v.page+1<v.pages);
        hint=awards?"Se valoran goles, asistencias, figuras, puntos, atajadas y vallas invictas. Juvenil hasta los 21 años.":
                    "Los goles individuales se acumulan desde la incorporación de esta función. Los amistosos quedan fuera.";

    } else if (v.tab==Stadium) {
        const auto gate=cm::estimate(c,team,nullptr,v.price);
        const auto cost=cm::expansionCost(team);
        tile(0,"Capacidad · nivel "+to_string(team.stadiumLevel),to_string(gate.capacity)+" plazas",mint);
        tile(1,"Asistencia estimada",to_string(gate.attendance)+" personas",ui::white());
        tile(2,"Taquilla estimada",formatMoneyValue(gate.income),ui::gold());
        box({24,217,974,532});
        line(228,"Nombre del estadio · "+cm::stadiumName(c,team),ui::white());
        button({742,267,948,309},Apply,"Guardar ajustes",true);
        for (int i=0;i<3;++i) {
            int x=44+306*i;
            button({x,325,x+293,367},Pricing+i,string(i==0?"Popular":i==1?"Normal":"Preferente")+
                "   ·   "+formatMoneyValue(12+i*6),v.price==i);
        }
        line(380,ground.date.empty()?"Aún no se ha registrado un partido de liga en casa.":
             "Último local · "+ground.date+" ante "+ground.opponent+"   ·   "+to_string(ground.attendance)+"/"+
             to_string(ground.capacity)+" asistentes   ·   "+formatMoneyValue(ground.revenue),mint);
        line(416,"Presupuesto "+formatMoneyValue(team.budget)+"    ·    Taquilla pendiente de abono "+formatMoneyValue(ground.pending),ui::muted());
        button({44,466,949,512},Upgrade,team.stadiumLevel>=5?"Ampliación máxima alcanzada":
            string(v.confirm?"Confirmar inversión":"Ampliar en 2500 plazas")+"    ·    "+formatMoneyValue(cost),v.confirm,team.stadiumLevel<5);
        hint="La asistencia se calcula con una capacidad simulada. Guarda la tarifa para aplicarla. El importe se abona al cierre semanal.";
    } else {
        tile(0,"Experiencia",to_string(dt.xp)+" XP",mint);
        tile(1,"Puntos disponibles",to_string(cm::availablePoints(dt)),ui::gold());
        tile(2,"Reputación",to_string(c.managerReputation),ui::white());
        box({24,219,974,532});
        const char* skills[]={"Táctica","Liderazgo","Preparación física"};
        const char* impact[]={"Mejora la creación de ocasiones.","Mejora la confianza en las charlas privadas.","Mejora la recuperación semanal de los jugadores."};
        for (int i=0;i<3;++i) {
            int y=240+i*72;
            text({44,y,690,y+29},string(skills[i])+"    ·    "+to_string(dt.skills[i])+" / 5",ui::white(),v.body);
            text({44,y+29,690,y+57},impact[i],ui::muted(),v.small);
            button({733,y,946,y+51},Skill+i,"Subir nivel · 1 punto",false,cm::availablePoints(dt)>0&&dt.skills[i]<5);
        }
        button({44,463,393,510},Staff,v.confirm?"Confirmar contratación":"Revisar cuerpo técnico",v.confirm);
        text({410,463,944,510},dt.xp>=750?"Nivel máximo de entrenador":
             "Faltan "+to_string(50-dt.xp%50)+" XP para el siguiente punto",mint,v.body,DT_RIGHT);
        hint="Partidos oficiales · Victoria 15 XP, empate 10 XP, derrota 6 XP y título 25 XP. Cada 50 XP ganas un punto.";
    }
    text({28,550,963,612},v.notice.empty()?hint:v.notice,v.notice.empty()?ui::muted():mint,v.body,DT_LEFT,true);
}

inline void syncEdit(HWND hwnd,Window& v) {
    if (!v.edit) return;
    if (v.tab!=Stadium) { ShowWindow(v.edit,SW_HIDE); return; }
    RECT rc{};
    GetClientRect(hwnd,&rc);
    SetWindowPos(v.edit,HWND_TOP,44*rc.right/1000,267*rc.bottom/620,680*rc.right/1000,42*rc.bottom/620,
                 SWP_SHOWWINDOW|SWP_NOACTIVATE);
}

inline void act(HWND hwnd,Window& v,int id) {
    if (id==Close) { DestroyWindow(hwnd); return; }
    auto& c=v.career;
    v.notice.clear();
    if (id!=Upgrade && id!=Staff) v.confirm=false;
    if (id>=Press && id<=Coach) {
        v.tab=id; v.page=0;
        if (id==Squad) v.focusPlayer(v.selected);
        syncEdit(hwnd,v);
    } else if (id==Previous || id==Next) {
        v.page=std::clamp(v.page+(id==Previous?-1:1),0,v.pages-1);
        if (v.tab==Squad && v.page*8<static_cast<int>(v.order.size())) v.selected=v.order[v.page*8];
    } else if (id>=Pick) v.focusPlayer(id-Pick);
    else if (id>=Skill && id<Skill+3) v.result(cm::improve(c,id-Skill));
    else if (id>=Pricing && id<Pricing+3) {
        v.price=id-Pricing;
        v.notice="Pulsa Guardar ajustes para confirmar la nueva tarifa.";
    } else if (id>=Private && id<Private+3)
        v.result(cm::talk(c,v.selected,static_cast<cm::Topic>(id-Private)));
    else if (id>=Reply && id<Reply+3) {
        const auto action=cm::press(c,v.conference?v.post:cm::pressAvailable(c,true),static_cast<cm::Answer>(id-Reply));
        v.answered=action.ok;
        v.result(action);
    }
    else if (id==Apply) {
        wchar_t name[100]{};
        GetWindowTextW(v.edit,name,100);
        v.result(cm::configureStadium(c,wideToUtf8(name),v.price));
    } else if (id==Staff) {
        if (v.confirm) {
            v.result(reviewStaffStructureService(c));
            v.confirm=false;
        } else {
            const auto proposal=cm::staffProposal(*c.myTeam);
            v.confirm=true;
            v.notice="Refuerzo recomendado · "+proposal.first+" · Coste "+formatMoneyValue(proposal.second)+
                     " · Presupuesto "+formatMoneyValue(c.myTeam->budget)+".";
        }
    } else if (id==Upgrade) {
        if (v.confirm) {v.result(upgradeClubService(c,ClubUpgrade::Stadium)); v.confirm=false;}
        else {v.confirm=true;v.notice="La ampliación se paga con el presupuesto del club. Pulsa Confirmar inversión para realizarla.";}
    }
    v.buttons.clear();
    InvalidateRect(hwnd,nullptr,FALSE);
}

inline LRESULT CALLBACK procedure(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_NCCREATE) {
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
        return TRUE;
    }
    auto* view=reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if (!view) return DefWindowProcW(hwnd,msg,wp,lp);
    auto& v=*view;
    RECT rc{}; GetClientRect(hwnd,&rc);
    switch (msg) {
        case WM_CREATE:
            v.body=ui::font(16,FW_SEMIBOLD,96);
            v.small=ui::font(14,FW_NORMAL,96);
            v.title=ui::font(23,FW_BOLD,96);
            v.edit=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",utf8ToWide(cm::club(v.career,*v.career.myTeam).ground.name).c_str(),
                WS_CHILD|WS_TABSTOP|ES_AUTOHSCROLL,0,0,0,0,hwnd,nullptr,GetModuleHandleW(nullptr),nullptr);
            if (v.edit) {
                SendMessageW(v.edit,WM_SETFONT,reinterpret_cast<WPARAM>(v.body),TRUE);
                SendMessageW(v.edit,EM_SETLIMITTEXT,64,0);
                SendMessageW(v.edit,0x1501,TRUE,reinterpret_cast<LPARAM>(L"Deja vacío para usar el nombre original"));
                gui_win32::dialogs::styleInput(v.edit);
            }
            return 0;
        case WM_SIZE: syncEdit(hwnd,v); InvalidateRect(hwnd,nullptr,FALSE); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{}; HDC dc=BeginPaint(hwnd,&ps);
            if (!IsRectEmpty(&rc)) {
                HDC buffer=CreateCompatibleDC(dc);
                HBITMAP frame=CreateCompatibleBitmap(dc,1000,620);
                auto old=SelectObject(buffer,frame);
                draw(v,buffer);
                SetStretchBltMode(dc,HALFTONE);
                SetBrushOrgEx(dc,0,0,nullptr);
                StretchBlt(dc,0,0,rc.right,rc.bottom,buffer,0,0,1000,620,SRCCOPY);
                SelectObject(buffer,old); DeleteObject(frame); DeleteDC(buffer);
            }
            EndPaint(hwnd,&ps);
            return 0;
        }
        case WM_LBUTTONUP: {
            if (IsRectEmpty(&rc)) return 0;
            POINT point{static_cast<short>(LOWORD(lp))*1000/rc.right,static_cast<short>(HIWORD(lp))*620/rc.bottom};
            for (const auto& b:v.buttons) if (PtInRect(&b.box,point)) {act(hwnd,v,b.id);break;}
            return 0;
        }
        case WM_MOUSEWHEEL:
            if (v.tab==History || v.tab==Awards || v.tab==Squad)
                act(hwnd,v,static_cast<short>(HIWORD(wp))>0?Previous:Next);
            return 0;
        case WM_KEYDOWN:
            if (wp==VK_ESCAPE) {DestroyWindow(hwnd);return 0;}
            break;
        case WM_CLOSE: DestroyWindow(hwnd);return 0;
        case WM_NCDESTROY:
            DeleteObject(v.body); DeleteObject(v.small); DeleteObject(v.title);
            SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);
            break;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}

inline bool show(gui_win32::AppState& state,int tab=Press,int player=-1,bool conference=false,bool post=false) {
    if (!state.career.myTeam) return false;
    Window v(state.career);
    v.tab=tab; v.conference=conference;
    if (conference) v.post=post;
    if (player>=0) v.focusPlayer(player);
    constexpr auto cls=L"ChileanFootballitoClub";
    const auto instance=GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.lpfnWndProc=procedure;
    wc.hInstance=instance;
    wc.lpszClassName=cls;
    wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
    if (!RegisterClassW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return false;
    RECT screen{}; SystemParametersInfoW(SPI_GETWORKAREA,0,&screen,0);
    const int width=std::min(1020,int(screen.right-screen.left));
    const int height=std::min(692,int(screen.bottom-screen.top));
    HWND hwnd=CreateWindowExW(0,cls,conference?L"Conferencia de prensa":L"Gestión del club",WS_POPUP|WS_CLIPCHILDREN,
        (screen.right+screen.left-width)/2,(screen.bottom+screen.top-height)/2,width,height,
        state.window,nullptr,instance,&v);
    if (!hwnd) return false;
    const bool enabled=IsWindowEnabled(state.window);
    if (enabled) EnableWindow(state.window,FALSE);
    gui_win32::dialogs::styleWindow(hwnd,gui_win32::dialogs::Panel::Club);
    syncEdit(hwnd,v);
    ShowWindow(hwnd,SW_SHOW); UpdateWindow(hwnd);
    MSG m{};
    while (IsWindow(hwnd)) {
        const BOOL result=GetMessageW(&m,nullptr,0,0);
        if (result<=0) {
            if (!result) PostQuitMessage(static_cast<int>(m.wParam));
            DestroyWindow(hwnd); break;
        }
        if (m.hwnd==v.edit && m.message==WM_KEYDOWN && (m.wParam==VK_ESCAPE || m.wParam==VK_RETURN)) {
            if (m.wParam==VK_RETURN) act(hwnd,v,Apply);
            SetFocus(hwnd);
            continue;
        }
        TranslateMessage(&m); DispatchMessageW(&m);
    }
    if (enabled && IsWindow(state.window)) {EnableWindow(state.window,TRUE); SetForegroundWindow(state.window);}
    return v.changed;
}

} // namespace club_window
