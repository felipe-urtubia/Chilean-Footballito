#pragma once
#include "gui/match_replays.h"
#include "footballito_match_modern_1454q5.h"

namespace footballito_replay_gallery {

namespace pitch = footballito_match_modern_1454q5;
using match_replays::Album;
using match_replays::Filter;

struct Gallery {
    match_replays::Player player;
    footballito_match_motion_1454q14c::MotionState motion;
    gui_win32::PitchPicker picker;
    bool open = false;
    DWORD lastTick = 0;
    static constexpr UINT_PTR timer = 0x5247;
    RECT back{}, field{}, prior{}, next{}, pause{}, restart{}, speed{}, pageBack{}, pageNext{};
    std::array<RECT,3> filters{};
    std::vector<RECT> rows;
    int first = 0, perPage = 1;

    void resetScene() {
        motion = {};
        picker = {};
        lastTick = GetTickCount();
    }

    void select(int index) {
        if (player.select(index)) resetScene();
    }

    void toggle() {
        if (player.elapsed >= player.duration) resetScene();
        player.toggle();
    }

    void filter(const Album& album, int choice) {
        if (player.show(album,static_cast<Filter>(choice))) resetScene();
    }

    bool tick() {
        if (player.paused) return false;
        const auto now = GetTickCount();
        player.tick(std::min<DWORD>(now-lastTick,120));
        lastTick = now;
        return true;
    }

    void click(POINT p, const Album& album) {
        if (PtInRect(&back,p)) open = false;
        else if (PtInRect(&pause,p)) toggle();
        else if (PtInRect(&restart,p)) select(player.selected);
        else if (PtInRect(&prior,p)) select(player.selected-1);
        else if (PtInRect(&next,p)) select(player.selected+1);
        else if (PtInRect(&speed,p)) player.slow = !player.slow;
        else if (PtInRect(&pageBack,p)) select(first-perPage);
        else if (PtInRect(&pageNext,p)) select(first+perPage);
        else if (PtInRect(&field,p)) picker.click(p.x,p.y);
        else {
            for (int i=0; i<3; ++i) if (PtInRect(&filters[i],p)) filter(album,i);
            for (int i=0; i<static_cast<int>(rows.size()); ++i)
                if (PtInRect(&rows[i],p)) select(first+i);
        }
    }

    void key(WPARAM key) {
        switch (key) {
            case VK_ESCAPE: open=false; break;
            case VK_SPACE: toggle(); break;
            case VK_LEFT: select(player.selected-1); break;
            case VK_RIGHT: select(player.selected+1); break;
            case VK_HOME: select(0); break;
            case VK_END: select(static_cast<int>(player.indices.size())-1); break;
        }
    }
};

inline const wchar_t* resultName(int type) {
    return type==match_replays::goal ? L"Gol" : type==match_replays::save ? L"Atajada" : L"Remate desviado";
}

inline void draw(Gallery& g,const Album& album,HDC dc,int width,int height) {
    using namespace pitch;
    auto& player = g.player;
    const int count = static_cast<int>(player.indices.size());
    if (!count) return;
    const auto& play = album.plays[player.indices[player.selected]];
    const auto& shot = play.shot;
    const bool compact = width < 1000 || height < 610;
    const int pad = compact ? 12 : 22;
    const int sideWidth = std::clamp(width*26/100,226,370);
    const int right = width-pad;
    const int side = right-sideWidth;
    const int leftEnd = side-pad;
    const int top = compact ? 76 : 96;
    const int bottom = height-pad;
    const int controls = bottom-(compact ? 35 : 42);
    const int fieldBottom = controls-(compact ? 45 : 57);
    const auto strong = font(compact ? 18 : 22,FW_BOLD,96);
    const auto body = font(compact ? 13 : 15,FW_SEMIBOLD,96);
    const auto small = font(compact ? 12 : 13,FW_SEMIBOLD,96);
    const COLORREF mint = RGB(102,235,187);
    const auto button = [&](RECT r,const std::wstring& name,bool enabled,bool active=false) {
        panel(dc,r,active ? RGB(12,87,72) : enabled ? RGB(19,54,71) : panelColor(),
              active ? green() : enabled ? RGB(52,99,120) : borderColor(),8);
        label(dc,{r.left+2,r.top,r.right-2,r.bottom},name,small,enabled ? white() : muted(),DT_CENTER);
    };
    const auto time = [](const match_replays::Action& a) { return wide(matchClock(a.minute,a.addedMinute)); };
    fill(dc,{0,0,width,height},background());
    g.back = {side,pad,right,top-16};
    button(g.back,L"‹  Volver al resumen",true,true);

    const auto striker = wide(album.shooter(play));
    const bool saved = shot.type==match_replays::save;
    const auto actor = saved ? wide(shot.keeper) : striker;
    const auto title = time(shot)+L"   "+resultName(shot.type)+(actor.empty() ? L"" : L"   ·   "+actor);
    label(dc,{pad,8,leftEnd,top/2+7},title,strong,shot.type==match_replays::goal ? gold() : white());
    auto detail = wide(album.clubs[saved ? !shot.away : shot.away]);
    if (saved) {
        if (!striker.empty()) detail += L"    ·    Remate de "+striker;
    } else {
        const auto assist=album.name(shot.away,shot.assisterIndex);
        if (!assist.empty()) detail += (shot.type==match_replays::goal ? L"    ·    Asistencia de " :
                                       L"    ·    Pase de ")+wide(assist);
    }
    label(dc,{pad,top/2+5,leftEnd,top-6},detail,body,muted());

    // Campo, camisetas y secuencia de la vista en vivo. La cámara usa su propio reloj.
    ViewData scene;
    scene.homeTeam=album.clubs[0];
    scene.awayTeam=album.clubs[1];
    scene.teams=play.teams;
    scene.playerNames={&album.players[0],&album.players[1]};
    scene.minute=shot.minute;
    scene.eventType=shot.type;
    scene.eventZone=shot.zone;
    scene.eventAway=shot.away;
    scene.shooterIndex=shot.shooterIndex;
    scene.assisterIndex=shot.assisterIndex;
    scene.animationFrame=player.elapsed/60.;
    scene.eventElapsedFrames=std::min(47.,scene.animationFrame);
    if (shot.type==match_replays::goal && scene.eventElapsedFrames>=42) scene.goal=&shot;
    g.field={pad,top,leftEnd,fieldBottom};
    drawLivePitch(dc,g.field,scene,96,g.motion,g.picker);
    const int trackY=fieldBottom+8;
    fill(dc,{pad,trackY,leftEnd,trackY+4},borderColor());
    fill(dc,{pad,trackY,pad+static_cast<int>((leftEnd-pad)*player.elapsed/player.duration),trackY+4},mint);
    const int marked=g.picker.selectedMarker();
    std::wstring hint = compact ? L"Pulsa un dorsal para identificar al jugador" :
        L"Pulsa un dorsal para ver el nombre    ·    Espacio para pausar    ·    ←  → para cambiar de jugada";
    if (marked>=0) hint=playerLabel(scene,marked/11,marked%11)+L"    ·    "+wide(album.clubs[marked/11]);
    label(dc,{pad,trackY+6,leftEnd,controls-2},hint,small,marked>=0 ? mint : muted(),DT_CENTER);
    const auto slot=[&](int i) -> RECT {
        return {pad+(leftEnd-pad+6)*i/5,controls,pad+(leftEnd-pad+6)*(i+1)/5-6,bottom};
    };
    g.prior=slot(0); g.pause=slot(1); g.restart=slot(2); g.speed=slot(3); g.next=slot(4);
    button(g.prior,L"‹  Anterior",player.selected>0);
    button(g.pause,player.elapsed>=player.duration ? L"Reproducir" : player.paused ? L"Continuar" : L"Pausar",true,true);
    button(g.restart,L"Reiniciar",true);
    button(g.speed,player.slow ? L"Velocidad ½×" : L"Velocidad 1×",true,player.slow);
    button(g.next,L"Siguiente  ›",player.selected+1<count);

    panel(dc,{side,top,right,bottom},panelColor(),borderColor(),12);
    const int l=side+9, r=right-9;
    label(dc,{l+4,top+2,r,top+39},L"Repeticiones 2D",body,white());
    label(dc,{l,top+2,r-4,top+39},std::to_wstring(player.selected+1)+L" / "+std::to_wstring(count),small,mint,DT_RIGHT);
    const wchar_t* captions[]={L"Todas",L"Goles",L"Atajadas"};
    for (int i=0;i<3;++i) {
        const bool enabled = i==0 || std::any_of(album.plays.begin(),album.plays.end(),[&](const auto& p) {
            return p.shot.type==(i==1 ? match_replays::goal : match_replays::save);
        });
        g.filters[i]={l+(r-l+4)*i/3,top+39,l+(r-l+4)*(i+1)/3-4,top+71};
        button(g.filters[i],captions[i],enabled,i==static_cast<int>(player.filter));
    }
    const int start=top+81, end=bottom-49;
    g.perPage=std::max(1,(end-start)/(compact ? 53 : 63));
    g.first=player.selected/g.perPage*g.perPage;
    g.rows.clear();
    const int rowHeight=std::min(79,(end-start)/g.perPage);
    for (int i=g.first;i<std::min(count,g.first+g.perPage);++i) {
        const auto& item=album.plays[player.indices[i]];
        const auto& a=item.shot;
        const int y=start+(i-g.first)*rowHeight;
        RECT row{l,y,r,y+rowHeight-5};
        g.rows.push_back(row);
        const bool current = i==player.selected;
        panel(dc,row,current ? RGB(12,67,62) : RGB(15,44,61),current ? mint : RGB(15,44,61),8);
        const int mid=(row.top+row.bottom)/2;
        const auto tint=a.type==match_replays::goal ? gold() : current ? mint : muted();
        const bool sideOfActor=a.type==match_replays::save ? !a.away : a.away;
        const auto kit=matchKit(scene,sideOfActor);
        panel(dc,{l+9,mid-6,l+20,mid+6},kit.shirt,kit.trim,4);
        label(dc,{l+27,y,l+79,row.bottom},time(a),body,tint,DT_CENTER);
        label(dc,{l+86,y+1,r-4,mid+2},resultName(a.type),small,tint);
        const auto name=a.type==match_replays::save ? a.keeper : album.shooter(item);
        auto shortName=wide(name.empty()?album.clubs[sideOfActor]:name);
        const auto space=shortName.find(L' ');
        if (r-l<270 && shortName.size()>15 && space!=std::wstring::npos && space>1)
            shortName=shortName.substr(0,1)+L"."+shortName.substr(space);
        label(dc,{l+86,mid-2,r-4,row.bottom-1},shortName,body,white());
    }
    g.pageBack={l,bottom-42,l+55,bottom-9};
    g.pageNext={r-55,bottom-42,r,bottom-9};
    button(g.pageBack,L"‹",g.first>0);
    button(g.pageNext,L"›",g.first+g.perPage<count);
    label(dc,{l+55,bottom-42,r-55,bottom-9},L"Página "+std::to_wstring(1+g.first/g.perPage)+L" / "+
          std::to_wstring((count+g.perPage-1)/g.perPage),small,muted(),DT_CENTER);
    if (strong) DeleteObject(strong);
    if (body) DeleteObject(body);
    if (small) DeleteObject(small);
}
} // namespace footballito_replay_gallery
