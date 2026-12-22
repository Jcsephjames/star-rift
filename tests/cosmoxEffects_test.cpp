// Exercise the workshop without a window, controller, or 3D assets.
#include "../tools/cosmox/workshop.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <random>

int main() {
    using namespace studio;
    namespace fs = std::filesystem;
    const auto original = fs::current_path();
    const auto tmp = fs::temp_directory_path()/("cosmox-effects-"+std::to_string(std::random_device{}()));
    if (!fs::create_directory(tmp)) return 1;
    fs::current_path(tmp);

    struct Category { int row; EffectKind kind; int Paint::*style; };
    constexpr Category categories[]{
        {0,EffectKind::Exhaust,&Paint::exhaust},
        {2,EffectKind::Trail,&Paint::trail},
        {4,EffectKind::Victory,&Paint::victory}
    };
    int balance = 0;
    for (auto category : categories) balance += effectItem(category.kind,1).price;
    const auto arcade = "playerCredits="+std::to_string(balance);
    std::ofstream("starrift_save.txt") << arcade << '\n';
    Workshop w;
    w.scene = Scene::Workshop;
    w.changeTab(int(Tab::Effects));
    assert(w.original.credits == balance && w.original.owns(EffectKind::Victory,victoryCount-1));

    // The colour picker renders a visible trail even on Clean burn. Applying
    // its tint must never copy the previewed style into the draft or history.
    w.setEffect(2);
    w.changeEffect(1);
    w.setEffect(3);
    w.editColour(6);
    w.pending = RED;
    assert(w.displayed().trail == 1);
    w.finishColour(true);
    assert(!w.paint().trail && ColorToInt(w.paint().trailColor) == ColorToInt(RED));
    w.step(false);
    assert(!w.dirty(0));

    for (auto [row,kind,style] : categories) {
        w.setEffect(row);
        const Paint before = w.paint();
        Paint expected = before;
        expected.*style = 1;
        w.changeEffect(1);
        assert(matches(w.displayed(),expected) && matches(w.paint(),before));
        assert(!w.original.store(0,0,"Locked",expected));
        w.beginSave();
        assert(w.tab == Tab::Effects && !w.choosingSlot);
        w.applyEffect();
        assert(w.dialog == Dialog::BuyEffect && w.choice == 0);
        w.decide(0);
        w.back();
        assert(w.scene == Scene::Workshop && matches(w.displayed(),before));
        assert(!w.original.owns(kind,1) && w.original.credits == balance);

        w.changeEffect(1);
        w.original.writable = false;
        w.applyEffect();
        w.decide(1);
        assert(matches(w.paint(),before) && !w.original.owns(kind,1) && w.original.credits == balance);
        w.original.writable = true;
        w.applyEffect();
        w.decide(1);
        balance -= effectItem(kind,1).price;
        const auto saved = loadProfile();
        assert(saved.owns(kind,1) && saved.credits == balance && saved.equipped[0] == -1);
        assert(matches(w.paint(),expected) && !w.original.buy(kind,1));
        w.step(false);
        assert(matches(w.paint(),before) && w.original.owns(kind,1) && w.original.credits == balance);
        w.step(true);
        assert(matches(w.paint(),expected));
    }

    // With no credits left, another ship can still use every purchase.
    Workshop other;
    other.chooseShip(1);
    other.scene = Scene::Workshop;
    other.changeTab(int(Tab::Effects));
    assert(other.original.credits == 0);
    for (auto [row,kind,style] : categories) {
        other.setEffect(row);
        other.changeEffect(1);
        other.applyEffect();
        assert(other.dialog == Dialog::None && other.paint().*style == 1);
        other.changeEffect(1);
        other.applyEffect();
        assert(other.dialog == Dialog::None && !other.original.owns(kind,2));
        assert(other.paint().*style == 1 && other.original.credits == 0);
        other.back();
    }
    other.beginSave();
    other.selectSlot();
    other.commit();
    assert(matches(loadProfile().designs[1].paint,other.paint()));
    std::string line;
    std::getline(std::ifstream("starrift_save.txt"),line);
    assert(line == arcade);

    fs::current_path(original);
    fs::remove_all(tmp);
}
