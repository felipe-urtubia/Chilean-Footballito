#pragma once
// FOOTBALLITO_SEQUENCE_1454Q14D: microsecuencias visuales de incidencias publicadas.
// No simula resultados ni crea eventos del motor. Solo aproxima acciones entre hitos.
#include "footballito_match_playback_1454q14d4.h"
#include "gui/match_formation.h"
#include <algorithm>

namespace footballito_match_sequence_1454q14d {
using match_formation::Point;
using match_formation::Role;
struct Scene {
    bool active = false;
    int phase = 0;
    Point ball{};
    double height = 0.0; // Altura visual en metros sobre el césped.
    int attacker = 0;
    int passer = 0;
    int runner = 0;
    int marker = 0;
    Point passTarget{}, runTarget{}, keeperTarget{};
    double direction = 1.0;
    double contact = 0.0;
    double reception = 0.0;
    bool outcome = false;
};

inline double unit(double t) { return std::clamp(t, 0.0, 1.0); }
inline double easing(double t) {
    t = unit(t);
    return t*t*(3.0-2.0*t);
}
inline Point between(Point a, Point b, double t) {
    return {a.x+(b.x-a.x)*t, a.y+(b.y-a.y)*t};
}

// Trabajar hacia la derecha y reflejar la jugada completa al cambiar de campo.
// Las carreras de apoyo son ilustrativas. El motor fija la zona y el resultado.
inline Scene build(int type, int zone, bool away, bool secondHalf, double elapsed,
                   const match_formation::Teams& teams = match_formation::defaultTeams,
                   int shooterIndex = -1, int assisterIndex = -1) {
    Scene out;
    if (!footballito_match_playback_1454q14d4::hasSequence(type) || zone < 1 || zone > 9) return out;
    const double f = std::clamp(elapsed, 0.0, 47.0);
    const int row = (zone-1)%3;
    const double side = row == 2 ? 1.0 : -1.0;
    const double lane = 0.5 + (row-1)*0.25;
    out.active = true;
    out.phase = static_cast<int>(f/12);
    out.attacker = away ? 1 : 0;
    out.direction = away == secondHalf ? 1.0 : -1.0;
    const auto& attack = teams[out.attacker];
    out.runner = attack.slotFor(shooterIndex);
    if (out.runner <= 0) out.runner = attack.nearest(Role::Forward, lane);
    out.passer = attack.slotFor(assisterIndex);
    if (out.passer <= 0 || out.passer == out.runner)
        out.passer = attack.nearest(Role::Midfielder, type == 7 ? 0.5 + side*0.5 : lane, out.runner);
    out.marker = teams[1-out.attacker].nearest(Role::Defender, 0.5 + side*0.10);
    if (out.passer < 0 || out.runner < 0) return {};
    out.keeperTarget = {0.944, 0.5 + (lane-0.5)*0.11};

    // Balística del centro y desaceleración por rodadura en los pases rasos.
    const auto flight = [&](Point from, Point to, double t, double apex, double bend) {
        const double arc = 4.0*t*(1.0-t);
        out.height = apex * arc;
        out.ball = between(from, to, t + (apex < 0.5 ? 0.16 : 0.035)*t*(1.0-t));
        out.ball.y += bend*arc;
    };
    if (type == 7) {
        const Point corner{0.982, 0.5+side*0.475};
        const Point landing{0.87, 0.5-side*0.055};
        out.passTarget = {0.956, corner.y-side*0.024};
        out.runTarget = between({0.68,0.5-side*0.14}, {0.847,landing.y}, easing((f-6)/29));
        out.keeperTarget = between({0.961,0.5+side*0.05}, {0.921,0.5}, easing((f-12)/24));
        const double t = unit((f-12)/25);
        flight(corner, landing, t, 4.6, side*0.024);
        out.ball.x -= 0.052*4*t*(1-t);
        if (f > 37) flight(landing, {0.79,0.5-side*0.14}, (f-37)/10, 0.64, 0.0);
    } else if (type == 9) {
        const Point start{0.25,lane}, launch{0.43,lane}, receive{0.67,0.5+(lane-0.5)*0.56};
        const double carry = easing(f/12), release = unit((f-12)/15), run = easing((f-27)/20);
        out.passTarget = between(start,launch,carry);
        out.passTarget.x -= 0.028;
        out.runTarget = between({0.48,0.5+side*0.15}, receive, easing(f/27));
        out.runTarget.x += 0.15*run - 0.028;
        out.runTarget.y += (0.5-receive.y)*run;
        if (f < 12) out.ball = between(start,launch,carry);
        else if (f < 27) flight(launch, receive, release, 0.22, side*0.025);
        else out.ball = between(receive,{0.82,0.5},run);
        out.contact = 1.0-release;
        out.reception = release;
    } else {
        const double depth = (2-(zone-1)/3)*0.063;
        const Point start{0.49-depth,lane};
        const Point launch{0.57-depth,lane+side*0.035};
        const Point receive{0.72-depth,0.5+(lane-0.5)*0.55};
        const Point strike{0.79-depth,0.5+(lane-0.5)*0.41};
        const double carry = easing(f/10), pass = unit((f-10)/11), touch = easing((f-21)/6);
        out.passTarget = between(start, launch, carry);
        out.passTarget.x -= 0.028;
        out.runTarget = between({0.59-depth,0.5+side*0.17}, receive, easing(f/21));
        out.runTarget = between(out.runTarget, strike, touch);
        out.runTarget.x += 0.055*easing((f-27)/18) - 0.028;
        out.contact = 1.0 - pass;
        out.reception = pass * (1.0-unit((f-27)/10));
        if (f < 10) out.ball = between(start,launch,carry);
        else if (f < 21) flight(launch,receive,pass,0.26,side*0.018);
        else if (f < 27) out.ball = between(receive,strike,touch);
        else {
            // Un único golpe hasta el arco. El arquero se lanza tras la salida del tiro.
            const Point end = type == 3 ? Point{1.0,0.5-side*0.043} :
                              type == 4 ? Point{1.0,0.5+side*0.118} :
                              type == 5 ? Point{0.925,0.5-side*0.034} : Point{0.916,0.5-side*0.04};
            const double t = unit((f-27)/15);
            flight(strike,end,t,type == 4 ? 2.5 : 1.55,-side*0.012);
            out.keeperTarget = between(out.keeperTarget,
                {type == 5 ? 0.948 : 0.955, type == 5 ? end.y : 0.5+side*0.022},
                easing((f-30)/11));
            out.outcome = f >= 42;
        }
    }
    if (out.direction < 0) {
        for (Point* p : {&out.ball, &out.passTarget, &out.runTarget, &out.keeperTarget}) p->x = 1.0-p->x;
    }
    return out;
}

inline void supportPlayers(const Scene& scene, int team, int slot, Point& pos,
                           const match_formation::Lineup& lineup) {
    if (!scene.active) return;
    const Role role = lineup.role(slot);
    const bool defender = role == Role::Defender;
    if (team == scene.attacker) {
        if (slot == scene.passer) pos = scene.passTarget;
        else if (slot == scene.runner) pos = scene.runTarget;
        else if (role == Role::Forward) {
            // Los otros puntas ocupan carriles separados al acompañar la jugada.
            pos.x = scene.runTarget.x - scene.direction*0.065;
            pos.y = lineup.position(slot, false, false).y;
        } else if (slot != 0) {
            pos.x += scene.direction * (defender ? 0.055 : 0.096);
            pos.y += (scene.ball.y-pos.y) * 0.11;
        }
    } else if (slot == 0) {
        pos = scene.keeperTarget;
    } else if (slot == scene.marker) {
        // El central acompaña al receptor entre el balón y la portería.
        pos = {scene.runTarget.x + scene.direction*0.067,
               scene.runTarget.y + (scene.runTarget.y <= 0.5 ? 0.058 : -0.058)};
    } else {
        pos.x += scene.direction * (defender ? 0.065 : 0.085);
        pos.y += (scene.ball.y-pos.y) * (defender ? 0.16 : 0.10);
    }
    pos.x = std::clamp(pos.x,0.03,0.97);
    pos.y = std::clamp(pos.y,0.04,0.96);
}
inline const wchar_t* phaseLabel(int type,int phase) {
    if (type==7) {
        const wchar_t* labels[]={L"Colocación",L"Lanzamiento",L"Centro",L"Disputa"};
        return labels[std::max(0,std::min(3,phase))];
    }
    if (type==9) {
        const wchar_t* labels[]={L"Recuperación",L"Salida",L"Avance",L"Llegada"};
        return labels[std::max(0,std::min(3,phase))];
    }
    const wchar_t* labels[]={L"Preparación",L"Pase",L"Remate",L"Desenlace"};
    return labels[std::max(0,std::min(3,phase))];
}
} // namespace footballito_match_sequence_1454q14d
