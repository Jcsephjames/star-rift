// Simulate an attached pad on a nonzero slot without opening a window.
#include "arcadeInput.hpp"
#include "combatOrders.hpp"
#include <cassert>

namespace {
float axes[8]{};
int press = -1, hold = -1, secondHold = -1;
int keyPress = -1, keyHeld = -1, secondKeyHeld = -1;
bool connected = true, space = false;
}
bool IsGamepadAvailable(int n) { return connected && n==1; }
bool IsGamepadButtonPressed(int n, int button) { return n==1 && button==press; }
bool IsGamepadButtonDown(int n, int button) { return n==1 && (button==hold || button==secondHold); }
float GetGamepadAxisMovement(int n,int axis) { assert(n==1); return axes[axis]; }
bool IsKeyDown(int key) { return key==keyHeld || key==secondKeyHeld; }
bool IsKeyPressed(int key) { return key==keyPress || (key==KEY_SPACE && space); }
bool IsMouseButtonPressed(int) { return false; }

static flight::Controls frame() {
    UpdateMenuStick();
    return ReadFlightControls();
}

static void checkEquipmentFlight() {
    auto equipment=[] { return ReadFlightControls({},false,FlightLayout::Equipment); };
    auto classic=[] { return ReadFlightControls({},false,FlightLayout::Arcade); };
    press=GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
    assert(BackPressed() && !BackPressed(false)); // B stays available for the second active item.
    press=GAMEPAD_BUTTON_MIDDLE_RIGHT;
    assert(PausePressed());
    keyPress=KEY_ESCAPE;
    assert(BackPressed(false));
    keyPress=-1;

    press=GAMEPAD_BUTTON_RIGHT_FACE_UP;
    assert(!equipment().flip && classic().flip);
    press=GAMEPAD_BUTTON_LEFT_FACE_UP;
    assert(equipment().flip && !classic().flip);
    press=GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
    assert(BombPressed() && !equipment().bomb && !classic().bomb); // Owned by UpdateBombs.
    press=-1;
    hold=GAMEPAD_BUTTON_LEFT_FACE_DOWN;
    assert(equipment().brake);
    hold=GAMEPAD_BUTTON_LEFT_FACE_LEFT;
    assert(equipment().turnRate==-120);
    hold=GAMEPAD_BUTTON_LEFT_FACE_RIGHT;
    assert(equipment().turnRate==120);
    hold=-1;
#ifdef STAR_RIFT_VITA
    axes[GAMEPAD_AXIS_LEFT_X]=1;
    assert(equipment().turnRate==175 && classic().turnRate==120);
    hold=GAMEPAD_BUTTON_RIGHT_FACE_LEFT;
    assert(equipment().turnRate==175 && classic().turnRate==175);
    axes[GAMEPAD_AXIS_LEFT_X]=0;
    secondHold=GAMEPAD_BUTTON_LEFT_FACE_RIGHT;
    assert(equipment().turnRate==120 && classic().turnRate==175);
    hold=secondHold=-1;
#endif
}

static void checkThrottle() {
    constexpr int boost=GAMEPAD_BUTTON_LEFT_TRIGGER_1, brake=GAMEPAD_BUTTON_RIGHT_TRIGGER_1;
    auto check=[](bool boosting,bool braking) {
        const auto input=frame();
        assert(input.boost==boosting && input.brake==braking);
        assert(!input.roll && !input.dodge.x && !input.dodge.y);
        const auto reserved=ReadFlightControls({},true);
        assert(reserved.boost==boosting && reserved.brake==braking);
    };
    press=hold=boost;
    check(true,false);
    press=-1;
    check(true,false); // Holding the bumper keeps boosting.
    press=secondHold=brake;
    check(false,true); // Brake wins while both are held.
    press=hold=-1;
    check(false,true);
    secondHold=-1;
    check(false,false);
    keyHeld=KEY_LEFT_SHIFT;
    check(true,false);
    keyHeld=KEY_S;
    check(false,true);
    keyHeld=-1;
}

static void checkStickDodges() {
    auto stick=[](float x,float y) {
        axes[GAMEPAD_AXIS_RIGHT_X]=x;
        axes[GAMEPAD_AXIS_RIGHT_Y]=y;
        const auto input=frame();
        assert(!input.roll && !input.boost && !input.brake);
        return input;
    };
    auto idle=[&](float x,float y) {
        const auto input=stick(x,y);
        assert(!input.dodge.x && !input.dodge.y);
    };
    idle(0,0);
    idle(.12f,-.15f);
    idle(.69f,0);
    axes[GAMEPAD_AXIS_LEFT_X]=-1;
    const auto right=stick(.70f,0);
    assert(right.turnRate==-120 && right.dodge.x==1 && !right.dodge.y);
    assert(ReadFlightControls({},true).dodge.x==1); // Same frame, D-pad reserved for orders.
    axes[GAMEPAD_AXIS_LEFT_X]=0;
    idle(1,0);
    idle(0,-1); // Sweeping the rim cannot start another roll.
    idle(.25f,.25f); // Radius is still above the release threshold.
    idle(-1,0);
    idle(.29f,0);
    const auto diagonal=stick(.48f,-.64f).dodge;
    assert(std::abs(diagonal.x-.6f)<.001f && std::abs(diagonal.y+.8f)<.001f);
    idle(0,0);
    assert(stick(0,1).dodge.y==1);
    idle(0,0);

    axes[GAMEPAD_AXIS_RIGHT_Y]=-1;
    UpdateMenuStick(); // Flicked in a menu, then held into flight.
    idle(0,-1);
    idle(0,0);
    connected=false;
    idle(1,0);
    connected=true;
    idle(1,0); // Reconnecting off-centre needs a release too.
    idle(0,0);
    assert(stick(-1,0).dodge.x==-1);
    idle(0,0);
}

static void checkRollDirections() {
    auto roll = [](float heading, flight::Controls input) {
        Vector2 pos{};
        flight::Roll bank;
        float reserve=250, stallTime=0;
        bool stalled=false;
        // Isolate wing rolls from cruise. A reversal uses the ship's entry speed.
        flight::Engine engine{input.roll ? 0.f : flight::kestrel.speed,1,250};
        engine.canFlip=true;
        flight::fly(pos,{heading,bank,reserve,stalled,stallTime},engine,input,flight::Roll::duration);
        return pos;
    };
    for (int side : {-1,1}) {
        keyPress=side<0 ? KEY_Z : KEY_X;
        auto input=frame();
        keyPress=-1;
        assert(input.roll==side && !input.dodge.x && !input.dodge.y);
        for (float heading : {0.f,45.f,135.f,180.f,225.f,315.f})
            assert(roll(heading,input).x*side>0);
        // When flying horizontally, the keyboard roll is vertical as before.
        assert(roll(90,input).y*side>0);
        assert(roll(270,input).y*side<0);
        input.flip=true;
        assert(roll(0,input).x*side>0);
    }
    axes[GAMEPAD_AXIS_RIGHT_X]=1;
    const auto right=frame();
    assert(std::abs(roll(180,right).x-flight::Roll::distance)<.001f);
    assert(roll(270,right).x>0);
    axes[GAMEPAD_AXIS_RIGHT_X]=0;
    frame();
    axes[GAMEPAD_AXIS_RIGHT_Y]=1;
    assert(roll(0,frame()).y>0); // A downward flick can dodge backwards.
    axes[GAMEPAD_AXIS_RIGHT_Y]=0;
    frame();
    // An escort dodging to starboard still uses its own right wing.
    assert(roll(180,{0,false,false,1}).x<0);
}

static void checkCombatOrders() {
    using namespace campaign;
    Flight f;
    CombatOrders orders;
    f.start(1,73,{},Faction::Relay,0,{{{},1,1,0},{{},2,2}});
    f.wings[0].role=Role::Wing;
    f.wings[1].role=Role::Miner;
    auto tick=[&] {
        UpdateMenuStick();
        orders.update(f,.016f,BackPressed(),false,{});
        const auto controls=ReadFlightControls(orders.consumed);
        press=keyPress=-1;
        return controls;
    };
    constexpr int up=GAMEPAD_BUTTON_LEFT_FACE_UP, down=GAMEPAD_BUTTON_LEFT_FACE_DOWN;
    constexpr int left=GAMEPAD_BUTTON_LEFT_FACE_LEFT, right=GAMEPAD_BUTTON_LEFT_FACE_RIGHT;
    press=up;
    tick();
    assert(!orders.open()); // No orders during the rift approach.
    for (int i=0;i<500 && !f.canReturn();++i) f.update(.016f,{});
    assert(f.canReturn());
    press=hold=up;
    tick();
    axes[GAMEPAD_AXIS_LEFT_X]=1;
    assert(orders.open() && tick().turnRate==120 && f.order==Order::Auto);
    axes[GAMEPAD_AXIS_LEFT_X]=0;
    press=GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
    assert(tick().bomb && orders.open()); // Face buttons still control the ship.
    press=GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
    tick();
    assert(!orders.open() && f.order==Order::Auto);
    hold=-1;
    auto issue=[&](int button,Order order) {
        press=up;
        tick();
        assert(orders.open());
        press=hold=button;
        auto input=tick();
        assert(!orders.open() && f.order==order && !input.turnRate && !input.brake && !input.flip);
        input=tick();
        assert(!input.turnRate && !input.brake);
        hold=-1;
        tick();
    };
    issue(up,Order::Attack);
    issue(left,Order::Mine);
    hold=left;
    assert(tick().turnRate<0); // Releasing restores normal D-pad flight input.
    hold=-1;
    issue(right,Order::Defend);
    issue(down,Order::Follow);
    issue(GAMEPAD_BUTTON_RIGHT_FACE_UP,Order::Auto);
    keyPress=KEY_UP;
    tick();
    keyPress=keyHeld=KEY_LEFT;
    assert(!tick().turnRate && f.order==Order::Mine);
    keyHeld=KEY_A;
    assert(tick().turnRate<0);
    keyHeld=-1;
    f.currents.clear();
    issue(up,Order::Attack);
    issue(left,Order::Attack); // Mining is unavailable without Veil Tears.
    f.wings[1].ship.hp=0;
    issue(down,Order::Follow);
    issue(up,Order::Follow); // The remaining Wing stays beside the commander.
    press=up;
    tick();
    f.wings[0].ship.hp=0;
    tick();
    assert(!orders.open());
}

int main() {
    axes[GAMEPAD_AXIS_LEFT_X]=.14f;
    axes[GAMEPAD_AXIS_LEFT_Y]=-.17f;
    auto idle=frame();
    assert(!idle.bomb && !idle.turnRate && !idle.boost && !idle.brake && !idle.roll);
    axes[GAMEPAD_AXIS_LEFT_X]=1;
    UpdateMenuStick();
    assert(PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT));
    UpdateMenuStick();
    assert(!PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT));
    assert(ReadFlightControls().turnRate==120);
    assert(ReadFlightControls({},true).turnRate==120);
#ifdef STAR_RIFT_VITA
    hold=GAMEPAD_BUTTON_RIGHT_FACE_LEFT; // Square, leaving both shoulders for throttle.
#else
    hold=GAMEPAD_BUTTON_LEFT_TRIGGER_2;
#endif
    assert(frame().turnRate==175);
    hold=GAMEPAD_BUTTON_LEFT_FACE_DOWN;
    assert(frame().brake);
    assert(!ReadFlightControls({},true).brake);
    hold=-1;
    auto tightTurn=[](bool enabled) {
#ifdef STAR_RIFT_VITA
        secondHold=enabled ? GAMEPAD_BUTTON_RIGHT_FACE_LEFT : -1;
#else
        axes[GAMEPAD_AXIS_LEFT_TRIGGER]=enabled ? 1 : 0;
#endif
    };
    tightTurn(true);
    assert(frame().turnRate==175);
    axes[GAMEPAD_AXIS_LEFT_X]=0;
    hold=GAMEPAD_BUTTON_LEFT_FACE_LEFT;
    assert(frame().turnRate==-175);
    assert(ReadFlightControls({},true).turnRate==0);
    tightTurn(false);
    assert(frame().turnRate==-120);
    hold=-1;
    for (int side : {-1,1}) {
        axes[GAMEPAD_AXIS_LEFT_X]=side*.59f; // Half travel beyond the 0.18 dead zone.
        assert(std::abs(frame().turnRate-side*60.f)<.001f);
        tightTurn(true);
        assert(std::abs(frame().turnRate-side*87.5f)<.001f);
        tightTurn(false);
        axes[GAMEPAD_AXIS_LEFT_X]=0;
        keyHeld=side<0 ? KEY_LEFT : KEY_RIGHT;
        assert(frame().turnRate==side*120);
        assert(ReadFlightControls({},true).turnRate==side*120);
        keyHeld=side<0 ? KEY_A : KEY_D;
        assert(frame().turnRate==side*120);
        secondKeyHeld=side<0 ? KEY_Q : KEY_E;
        assert(frame().turnRate==side*175);
        keyHeld=-1;
        assert(frame().turnRate==side*175);
        axes[GAMEPAD_AXIS_LEFT_X]=side;
        assert(frame().turnRate==side*175);
        secondKeyHeld=-1;
        assert(frame().turnRate==side*120);
        axes[GAMEPAD_AXIS_LEFT_X]=0;
    }
    checkThrottle();
    checkStickDodges();
    checkEquipmentFlight();
    press=GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
    assert(ConfirmPressed() && frame().bomb);
    hold=press;
    press=-1;
    assert(!frame().bomb); // Holding A after launch cannot drop a bomb.
    hold=-1;
    press=GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
    assert(BackPressed());
    press=GAMEPAD_BUTTON_RIGHT_FACE_UP;
    assert(frame().flip);
    press=GAMEPAD_BUTTON_MIDDLE_RIGHT;
    assert(PausePressed());
    press=-1;
    checkRollDirections();
    checkCombatOrders();
    connected=false;
    const auto disconnected=frame();
    assert(!PausePressed() && !disconnected.bomb && !disconnected.brake);
    keyPress=KEY_LEFT_CONTROL;
    assert(frame().flip);
    keyPress=KEY_RIGHT_CONTROL;
    assert(frame().flip);
    keyPress=-1;
    assert(!frame().flip);
    space=true;
    assert(frame().bomb);
}
