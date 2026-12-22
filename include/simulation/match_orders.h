#pragma once

#include <algorithm>
#include <vector>

namespace match_orders {

enum class Duty { Normal, Attack, Hold, Mark };

struct Order {
    int player = -1;
    Duty duty = Duty::Normal;
    int target = -1;
};

// Se identifica al futbolista por su índice de plantilla, no por la posición.
// Una sustitución nunca transfiere la orden al nuevo ocupante del puesto.
inline void set(std::vector<Order>& orders, Order next) {
    for (auto& order : orders) {
        if (order.player == next.player) { order = next; return; }
    }
    orders.push_back(next);
}

inline bool contains(const std::vector<int>& xi, int index) {
    return index >= 0 && std::find(xi.begin(),xi.end(),index) != xi.end();
}

inline bool valid(Order order, const std::vector<int>& xi, const std::vector<int>& rivals) {
    return contains(xi,order.player) &&
           (order.duty != Duty::Mark || contains(rivals,order.target));
}

inline const char* label(Duty duty) {
    switch (duty) {
        case Duty::Attack: return "Atacar más";
        case Duty::Hold: return "Quedarse atrás";
        case Duty::Mark: return "Marcar";
        default: return "Sin orden";
    }
}

} // namespace match_orders
