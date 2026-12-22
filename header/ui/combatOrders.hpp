#pragma once
#include "arcadeInput.hpp"
#include "campaignFlight.hpp"

namespace campaign {
// This is an input layer over live flight. It never owns the simulation clock.
class CombatOrders {
public:
    bool open() const { return expanded; }
    int top() const;
    void update(Flight& flight, float dt, bool cancel, bool click, Vector2 mouse);
    void draw(const Flight& flight) const;
    ConsumedDirection consumed;
private:
    bool expanded = false;
    float slide = 0;
};
}
