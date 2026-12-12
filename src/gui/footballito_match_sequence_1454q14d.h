#pragma once
// FOOTBALLITO_SEQUENCE_1454Q14D: microsecuencias visuales de incidencias publicadas.
// No simula resultados ni crea eventos del motor. Solo aproxima acciones entre hitos.
#include <algorithm>
#include <array>

namespace footballito_match_sequence_1454q14d {
struct Point { double x=0.5; double y=0.5; };
struct Scene {
    bool active = false;
    Point ball{};
    int phase = 0;
};
inline double clamp(double x, double low, double high) {
    return std::max(low, std::min(high,x));
}
inline double easing(double x) {
    x=clamp(x,0.0,1.0);
    return x*x*(3.0-2.0*x);
}
inline Point between(const Point& a,const Point& b,double fraction) {
    const double t=easing(fraction);
    return {a.x+(b.x-a.x)*t, a.y+(b.y-a.y)*t};
}
inline bool hasSequence(int type) {
    return type==1 || type==2 || type==3 || type==4 ||
           type==5 || type==7 || type==9;
}
// Exactamente cuatro tramos: inicio, pase, desarrollo y desenlace.
// Las combinaciones interiores son estimaciones VISUALES, no pases registrados.
inline Scene build(int type,int zone,bool away,bool secondHalf,int elapsedFrames) {
    Scene out;
    if (!hasSequence(type) || zone < 1 || zone > 9) return out;
    out.active=true;
    const int column=(zone-1)/3;
    const int row=(zone-1)%3;
    const double fieldX[3]={0.24,0.51,0.78};
    const double fieldY[3]={0.23,0.50,0.77};
    const bool right=(away==secondHalf);
    const double dir=right?1.0:-1.0;
    const double zoneX=right?fieldX[column]:(1.0-fieldX[column]);
    const double zoneY=fieldY[row];
    const double goalX=right?0.976:0.024;
    const double saveX=right?0.91:0.09;
    std::array<Point,5> path{};
    if (type==7) { // Corner: sacar, centrar, disputar; no inventar remate o gol.
        const double cy=zoneY < 0.5 ? 0.055 : 0.945;
        const double cx=right?0.973:0.027;
        path={{{cx,cy},{cx,cy},{cx-dir*0.075,cy<0.5?0.25:0.75},
                {cx-dir*0.14,cy<0.5?0.45:0.55},
                {cx-dir*0.20,cy<0.5?0.58:0.42}}};
    } else if (type==9) { // Contragolpe: recuperacion, avance, pase, progresion.
        const double startX=right?0.20:0.80;
        path={{{startX,zoneY},{startX+dir*0.15,zoneY},
                {startX+dir*0.35,0.5+(zoneY-0.5)*0.5},
                {startX+dir*0.52,0.5+(zoneY-0.5)*0.25},
                {startX+dir*0.65,0.5}}};
    } else { // Remate, ocasion clara, gol, desviado o atajada.
        const double preX=clamp(zoneX-dir*0.20,0.08,0.92);
        const double nearX=clamp(zoneX-dir*0.09,0.08,0.92);
        Point end{saveX,0.5};
        if (type==3) end={goalX,0.5};
        if (type==4) end={goalX,zoneY < 0.5 ? 0.11 : 0.89};
        if (type==1 || type==2) end={saveX,zoneY < 0.5 ? 0.43 : 0.57};
        path={{{preX,clamp(zoneY+0.13,0.08,0.92)},
                {nearX,clamp(zoneY-0.06,0.08,0.92)},
                {zoneX,zoneY},
                {zoneX+(end.x-zoneX)*0.50,zoneY+(end.y-zoneY)*0.50},
                end}};
    }
    const double time=clamp(static_cast<double>(elapsedFrames)/48.0,0.0,1.0); // FOOTBALLITO_PLAYBACK_1454Q14D4
    const double scaled=time*4.0;
    out.phase=std::min(3,static_cast<int>(scaled));
    const double local=scaled-static_cast<double>(out.phase);
    out.ball=between(path[static_cast<std::size_t>(out.phase)],
                     path[static_cast<std::size_t>(out.phase+1)],local);
    out.ball.x=clamp(out.ball.x,0.015,0.985);
    out.ball.y=clamp(out.ball.y,0.015,0.985);
    return out;
}
inline void supportPlayers(int team,int slot,int type,int zone,bool away,
                           bool secondHalf,int elapsedFrames,double& x,double& y) {
    if (slot<1 || slot>10 || team<0 || team>1) return;
    const Scene scene=build(type,zone,away,secondHalf,elapsedFrames);
    if (!scene.active) return;
    const bool attacking=(team==(away?1:0));
    // Cuantos mas cerca del ataque, mayor apoyo; se preserva la estructura.
    double weight=0.0;
    if (attacking) {
        if (slot>=9) weight=0.21;
        else if (slot>=5 && slot<=7) weight=0.15;
        else if (slot==8) weight=0.10;
    } else {
        if (slot==2 || slot==3) weight=0.12;
        else if (slot==5 || slot==6) weight=0.08;
    }
    const double arrive=easing(clamp(static_cast<double>(elapsedFrames)/10.0,0.0,1.0));
    weight*=arrive;
    x=clamp(x+(scene.ball.x-x)*weight,0.035,0.965);
    y=clamp(y+(scene.ball.y-y)*weight*0.58,0.035,0.965);
}
inline const wchar_t* phaseLabel(int type,int phase) {
    if (type==7) {
        const wchar_t* labels[]={L"COLOCACION",L"LANZAMIENTO",L"CENTRO",L"DISPUTA"};
        return labels[std::max(0,std::min(3,phase))];
    }
    if (type==9) {
        const wchar_t* labels[]={L"RECUPERACION",L"SALIDA",L"AVANCE",L"LLEGADA"};
        return labels[std::max(0,std::min(3,phase))];
    }
    const wchar_t* labels[]={L"PREPARACION",L"PASE",L"REMATE",L"DESENLACE"};
    return labels[std::max(0,std::min(3,phase))];
}
} // namespace footballito_match_sequence_1454q14d
