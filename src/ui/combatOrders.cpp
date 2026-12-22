#include "combatOrders.hpp"
#include "campaignStyle.hpp"

namespace campaign {
namespace {
constexpr int left=18, width=177, pitch=36;
struct Binding {
    int key, button;
    Order order;
    const char* arrow;
    const char* name;
};
constexpr Binding commands[]{
    {KEY_UP,    GAMEPAD_BUTTON_LEFT_FACE_UP,    Order::Attack, "↑","Attack"},
    {KEY_LEFT,  GAMEPAD_BUTTON_LEFT_FACE_LEFT,  Order::Mine,   "←","Mine"},
    {KEY_DOWN,  GAMEPAD_BUTTON_LEFT_FACE_DOWN,  Order::Follow, "↓","Follow me"},
    {KEY_RIGHT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT, Order::Defend, "→","Defend"}
};

bool enabled(const Flight& f,Order order) {
    if (order==Order::Follow) return true;
    if (order==Order::Mine && !f.hasTears()) return false;
    return std::any_of(f.wings.begin(),f.wings.end(),[](const Escort& s) {
        return s.ship.hp>0 && s.role!=Role::Wing;
    });
}
}

int CombatOrders::top() const {
    constexpr int height=pitch*std::size(commands)+20;
    return 810-height+int(std::round(height*(1-slide)*(1-slide)));
}

void CombatOrders::update(Flight& f,float dt,bool cancel,bool click,Vector2 mouse) {
    consumed.update();
    if (!f.canReturn() || !f.liveWings()) {
        expanded=false;
        slide=0;
        return;
    }
    if (cancel) expanded=false;
    else if (!expanded) {
        expanded=IsKeyPressed(KEY_UP) || PadPressed(GAMEPAD_BUTTON_LEFT_FACE_UP);
    } else if (IsKeyPressed(KEY_R) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP)) {
        if (PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP)) consumed.button=GAMEPAD_BUTTON_RIGHT_FACE_UP;
        f.issue(Order::Auto);
        expanded=false;
    } else {
        // The stick and WASD keep flying. Only a fresh direction selects an order.
        int y=top();
        for (const auto& c : commands) {
            const bool key=IsKeyPressed(c.key), pad=PadPressed(c.button);
            const bool hit=click && mouse.x>=left && mouse.x<left+width && mouse.y>=y && mouse.y<y+pitch;
            if (key || pad || hit) {
                consumed={key ? c.key : KEY_NULL,pad ? c.button : GAMEPAD_BUTTON_UNKNOWN};
                if (enabled(f,c.order)) f.issue(c.order);
                expanded=false;
                break;
            }
            y+=pitch;
        }
    }
    slide=std::clamp(slide+dt*(expanded ? 6.f : -9.f),0.f,1.f);
}

void CombatOrders::draw(const Flight& f) const {
    if (slide<=0 || !f.canReturn() || !f.liveWings()) return;
    const Color accent=styleFor(f.factionId()).accent;
    const float alpha=std::min(1.f,slide*2.5f);
    int y=top();
    DrawRectangleRounded({left,float(y-4),width,pitch*std::size(commands)+8},.12f,6,
                         Fade({6,13,27,255},.82f*alpha));
    for (const auto& c : commands) {
        const bool ready=enabled(f,c.order);
        const bool current=ready && f.order==c.order;
        const float opacity=ready ? alpha : .39f*alpha;
        DrawRectangleRounded({left+9,float(y+4),28,28},.32f,5,Fade(accent,(current ? 1.f : .16f)*opacity));
        centre(c.arrow,left+23,y+5,22,Fade(current ? ink : accent,opacity));
        label(c.name,left+49,y+8,19,Fade(current ? accent : paper,opacity));
        y+=pitch;
    }
}
}
