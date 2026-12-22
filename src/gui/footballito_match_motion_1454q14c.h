#pragma once
// Estado de una sola reproducción. Las posiciones se expresan como fracciones
// de la cancha y las distancias de separación en metros aproximados.
#include "footballito_match_sequence_1454q14d.h"
#include "simulation/match_orders.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace footballito_match_motion_1454q14c {
namespace seq = footballito_match_sequence_1454q14d;
using seq::Point;
using Players = std::array<Point, 22>;

struct MotionState {
    Players current{}, velocity{};
    Point ball{}, source{};
    double height = 0, sourceHeight = 0;
    double frame = -1, transition = -1, elapsed = -1;
    std::string home, away;
    int minute = -1, event = -1;
    bool secondHalf = false;
    int carrier = -1;
    bool passing = false;
};

inline void separate(Players& players, double strength, const match_formation::Teams& teams) {
    constexpr double gap = 4.45;
    for (size_t i = 0; i < players.size(); ++i) {
        if (!teams[i/11].present(i%11)) continue;
        auto& p = players[i];
        for (size_t j = i+1; j < players.size(); ++j) {
            if (!teams[j/11].present(j%11)) continue;
            auto& q = players[j];
            double dx = (q.x-p.x)*105, dy = (q.y-p.y)*68;
            const double d2 = dx*dx+dy*dy;
            if (d2 >= gap*gap) continue;
            const double distance = std::sqrt(d2);
            if (distance < 0.0001) { dx = 0; dy = 1; }
            const double k = strength * 0.5*(gap-distance) / (distance < 0.0001 ? 1 : distance);
            p.x -= k*dx/105; p.y -= k*dy/68;
            q.x += k*dx/105; q.y += k*dy/68;
        }
    }
    for (auto& p : players) {
        p.x = std::clamp(p.x,0.03,0.97);
        p.y = std::clamp(p.y,0.04,0.96);
    }
}

inline void movePlayers(MotionState& state, const Players& targets, double dt, bool halftime,
                        const match_formation::Teams& teams = match_formation::defaultTeams) {
    // Subpasos para que una subida de velocidad no haga saltar a los jugadores.
    while (dt > 0.0001) {
        const double step = std::min(0.25, dt);
        dt -= step;
        const double gain = 1.0-std::exp(-2.4*step);
        for (size_t i=0; i<targets.size(); ++i) {
            auto& p = state.current[i];
            auto& v = state.velocity[i];
            const double dx = targets[i].x-p.x, dy = targets[i].y-p.y;
            const double metres = std::hypot(105*dx,68*dy);
            const double speed = halftime ? 6.5 : 2.7;
            const double k = std::min(halftime ? 1.0 : 0.62, speed/std::max(0.001,metres));
            v.x += (dx*k - v.x)*gain;
            v.y += (dy*k - v.y)*gain;
            p.x += v.x*step;
            p.y += v.y*step;
        }
        if (!halftime) separate(state.current, gain, teams);
    }
}

// Cuando no hay una incidencia en reproducción, circular el balón entre
// líneas sin generar comentarios, posesión ni estadísticas.
inline int circulationPlayer(const match_formation::Teams& teams, int step) {
    static constexpr double lanes[] = {0.12,0.48,0.88,0.84, 0.66,0.38,0.14,0.16};
    const int team = step / 8;
    const auto role = step % 4 == 3 ? seq::Role::Forward : seq::Role::Midfielder;
    const int slot = teams[team].nearest(role, lanes[step % 8]);
    return slot < 0 ? -1 : team*11+slot;
}

inline Point circulation(const Players& players, double frame, bool secondHalf,
                         const match_formation::Teams& teams) {
    const int leg = static_cast<int>(frame/18) % 16;
    const double t = std::fmod(frame,18.0);
    auto foot = [&](int step) {
        const int player = circulationPlayer(teams, step);
        if (player < 0) return Point{};
        auto p = players[player];
        p.x += ((player >= 11) == secondHalf ? 1 : -1)*(0.031+0.002*std::sin(frame*0.54));
        return p;
    };
    const double pass = seq::unit((t-7)/11);
    const auto from=foot(leg), to=foot((leg+1)%16);
    const double arc=pass*(1-pass)*(leg%2 ? 0.16 : -0.16);
    auto ball=seq::between(from,to,pass+0.14*pass*(1-pass));
    ball.x=std::clamp(ball.x-(to.y-from.y)*arc,0.02,0.98);
    ball.y=std::clamp(ball.y+(to.x-from.x)*arc,0.02,0.98);
    return ball;
}

// Cada destino se calcula con el mismo instante de la posesión. El interpolador
// conserva la aceleración, la separación y los contactos de la jugada principal.
inline void coordinate(Players& targets,const match_formation::Teams& teams,double frame,bool secondHalf,
                       const seq::Scene& scene,int us,const std::vector<match_orders::Order>& orders) {
    const int leg=static_cast<int>(frame/18)%16;
    const int receiver=circulationPlayer(teams,(leg+1)%16);
    const int side=scene.active ? scene.attacker : leg/8;
    const double direction=(side==0)!=secondHalf ? 1.0 : -1.0;
    const Point ball=scene.active ? scene.ball : circulation(targets,frame,secondHalf,teams);
    const double depth=direction>0 ? ball.x : 1.0-ball.x;
    const double run=seq::easing(std::fmod(frame,18.0)/12.0);
    const int cover=teams[1-side].nearest(seq::Role::Defender,ball.y,scene.active ? scene.marker : -1);
    for (int t=0;t<2;++t) for (int slot=0;slot<11;++slot) {
        if (!teams[t].present(slot)) continue;
        auto& p=targets[t*11+slot];
        const auto role=teams[t].role(slot);
        if (slot==0) {
            if (scene.active && t!=side) continue;
            // El arquero achica hacia la bisectriz del ángulo de tiro.
            const double own=t==side ? depth : 1.0-depth;
            const double step=0.038+std::clamp(own,0.0,0.55)*0.12;
            p.x=((t==0)!=secondHalf) ? step : 1.0-step;
            p.y=0.5+std::clamp((ball.y-0.5)*step/std::max(0.12,own),-0.079,0.079);
        } else if (t==side) {
            if (scene.active && (slot==scene.passer || slot==scene.runner)) continue;
            if (!scene.active && t*11+slot==receiver) {
                p.x+=direction*0.046*run;
                p.y+=std::clamp(p.y-ball.y,-0.15,0.15)*0.21*run;
            } else if (role==seq::Role::Forward) {
                const double diagonal=0.5+0.5*std::sin(frame*0.085+slot*2.1);
                p.x+=direction*(0.024+0.065*diagonal);
                p.y+=(0.5-p.y)*diagonal*0.25;
            } else if (role==seq::Role::Midfielder) {
                p.y+=(ball.y-p.y)*0.14;
            }
        } else if (slot==cover) {
            p.x+=direction*0.032;
            p.y+=(ball.y-p.y)*0.39;
        } else if (role==seq::Role::Defender && (!scene.active || slot!=scene.marker)) {
            p.y+=(ball.y-p.y)*0.18;
        }
    }
    const double forward=(us==0)!=secondHalf ? 1.0 : -1.0;
    for (const auto& cmd : orders) {
        const int i=teams[us].slotFor(cmd.player);
        if (i<0 || (scene.active && (us==side ? (i==scene.passer || i==scene.runner) : i==0))) continue;
        auto& p=targets[us*11+i];
        if (cmd.duty==match_orders::Duty::Attack) p.x+=forward*0.083;
        if (cmd.duty==match_orders::Duty::Hold) p.x-=forward*0.071;
        if (cmd.duty==match_orders::Duty::Mark && us!=side) {
            const int rival=teams[1-us].slotFor(cmd.target);
            if (rival<0) continue;
            auto target=targets[(1-us)*11+rival];
            target.x-=forward*0.046;
            p=seq::between(p,target,0.91);
        }
    }
    for (auto& p : targets) {
        p.x=std::clamp(p.x,0.03,0.97);
        p.y=std::clamp(p.y,0.04,0.96);
    }
}

inline void advance(MotionState& state, const Players& targets, double frame, int minute,
                    const std::string& home, const std::string& away, bool halftime, bool secondHalf,
                    const seq::Scene& scene, int type, double elapsed,
                    const match_formation::Teams& teams = match_formation::defaultTeams) {
    // El córner es una reanudación a balón parado. Empezar su toma con el
    // lanzador en el banderín evita obligarlo a cruzar la cancha en un segundo.
    const bool corner = scene.active && type == 7 && (state.event != type || elapsed < state.elapsed);
    const bool reset = state.frame < 0 || frame < state.frame || minute < state.minute ||
        home != state.home || away != state.away || secondHalf != state.secondHalf || corner;
    if (reset) {
        state = MotionState{};
        state.home = home;
        state.away = away;
        state.current = targets;
        state.velocity.fill({0,0});
        if (!halftime) separate(state.current,1.0,teams);
    } else if (frame > state.frame) {
        movePlayers(state, targets, std::min(4.0,frame-state.frame),halftime,teams);
    }
    Point ball = scene.active ? scene.ball : circulation(state.current,frame,secondHalf,teams);
    if (scene.active) {
        // El pase sale del pie del jugador que realmente se dibuja. Al llegar,
        // el balón sigue el toque del receptor hasta el golpeo.
        auto adjust = [&](int slot, Point target, double weight) {
            const Point p = state.current[scene.attacker*11+slot];
            ball.x += (p.x-target.x)*weight;
            ball.y += (p.y-target.y)*weight;
        };
        adjust(scene.passer,scene.passTarget,scene.contact);
        adjust(scene.runner,scene.runTarget,scene.reception);
        if (type == 5 && elapsed > 36 && teams[1-scene.attacker].present(0)) {
            const auto keeper = state.current[(1-scene.attacker)*11];
            ball = seq::between(ball, {keeper.x-scene.direction*0.024,keeper.y},
                                seq::easing((elapsed-36)/6));
        }
    }
    const int event = scene.active ? type : 0;
    if (!reset && (event != state.event || (event && elapsed < state.elapsed))) {
        state.source = state.ball;
        state.sourceHeight = state.height;
        state.transition = frame;
    }
    const double blend = state.transition < 0 ? 1.0 :
        seq::easing(event ? elapsed/10.0 : (frame-state.transition)/8.0);
    state.ball = seq::between(state.source,ball,blend);
    const double flight=seq::unit((std::fmod(frame,18.0)-7)/11);
    const double height=scene.active ? scene.height : 1.6*flight*(1.0-flight);
    state.height = state.sourceHeight+(height-state.sourceHeight)*blend;
    // Solo atribuir la conducción al jugador que toca el balón. Durante un
    // pase se puede identificar al lanzador sin señalar a un rival cercano.
    state.carrier = -1;
    state.passing = false;
    if (!halftime && blend >= 0.85) {
        if (!scene.active) {
            state.carrier = circulationPlayer(teams, static_cast<int>(frame/18) % 16);
            state.passing = std::fmod(frame,18.0) > 7;
        } else if (type == 5 && scene.outcome && teams[1-scene.attacker].present(0)) {
            state.carrier = (1-scene.attacker)*11;
        } else if (type == 7 || elapsed < (type == 9 ? 27 : 21)) {
            if (type != 7 || elapsed < 37) {
                state.carrier = scene.attacker*11 + scene.passer;
                state.passing = elapsed > (type == 7 || type == 9 ? 12 : 10);
            }
        } else if (type == 9 || elapsed <= 27) {
            state.carrier = scene.attacker*11 + scene.runner;
        }
        if (state.carrier >= 0 && !state.passing) {
            const Point p = state.current[state.carrier];
            if (state.height > 0.8 || std::hypot((p.x-state.ball.x)*105, (p.y-state.ball.y)*68) > 4.7)
                state.carrier = -1;
        }
    }
    state.frame = frame;
    state.minute = minute;
    state.event = event;
    state.elapsed = elapsed;
    state.secondHalf = secondHalf;
}
}  // namespace footballito_match_motion_1454q14c
