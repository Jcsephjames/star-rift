void checkEquipmentInputs() {
    using namespace riftGear;
    constexpr int face[]={GAMEPAD_BUTTON_RIGHT_FACE_DOWN, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT,
                          GAMEPAD_BUTTON_RIGHT_FACE_LEFT, GAMEPAD_BUTTON_RIGHT_FACE_UP};
    constexpr int keys[]={KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR};
    constexpr const char* labels[]={PAD_SOUTH_TEXT,PAD_EAST_TEXT,PAD_WEST_TEXT,PAD_NORTH_TEXT};
    auto pad=[](int pressedButton) {
        button=pressedButton;
        frame();
        button=-1;
    };
    const int previousShip=player.starshipType;
    player.SetStarshipType(quickDraft.id); // Can flip, so an accidental Y binding is observable.
    cardsEnabled=true;
    asteroidsMode=false;
    enemiesOn=true;

    auto checkOrder=[&](std::array<Kind,4> order) {
        for (bool keyboard : {false,true}) {
            game.InitGame();
            std::array<Kind,4> bindings{};
            int count=0;
            for (const auto item : order) {
                assert(binding(item)==(item==Kind::Repair ? -1 : count)); // Draft preview.
                ApplyRunUpgrade(id(item),UpgradeRarity::COMMON);
                if (item==Kind::Repair) {
                    assert(binding(item)==-1);
                    continue;
                }
                assert(binding(item)==count);
                assert(buttonLabel(item)==std::string(labels[count]));
                assert(keyboardLabel(item)==std::to_string(count+1));
                bindings[count++]=item;
            }
            assert(rack.count==4);
            // A capacity upgrade must leave the assigned button in place.
            ApplyRunUpgrade(UPGRADE_BOMB_RACK,UpgradeRarity::RARE);
            int ammo=GetBombAmmo();
            assert(ammo==bomb::standardCapacity+1);
            frame(KEY_SPACE);
            assert(GetBombAmmo()==ammo);
            for (int i=0;i<4;++i) {
                if (keyboard) frame(keys[i]);
                else pad(face[i]);
                if (i<count && bindings[i]==Kind::Bomb) --ammo;
                assert(GetBombAmmo()==ammo && !game.pauseMenuOpen && player.direction==0);
                for (int j=0;j<count;++j)
                    assert(active(bindings[j])==(j<=i && bindings[j]!=Kind::Bomb));
                assert(!active(Kind::Repair));
            }
        }
    };
    // Each active, including Bomb Bay, occupies every possible button once.
    std::array<Kind,4> order{Kind::Blades,Kind::Scrap,Kind::Shield,Kind::Bomb};
    for (int i=0;i<4;++i) {
        checkOrder(order);
        std::rotate(order.begin(),order.begin()+1,order.end());
    }
    checkOrder({Kind::Repair,Kind::Shield,Kind::Bomb,Kind::Blades});
    checkOrder({Kind::Scrap,Kind::Repair,Kind::Shield,Kind::Bomb});

    game.InitGame();
    pad(face[1]);
    assert(!game.pauseMenuOpen); // B is reserved even before a second pickup.
    ApplyRunUpgrade(id(Kind::Bomb),UpgradeRarity::COMMON);
    ApplyRunUpgrade(id(Kind::Scrap),UpgradeRarity::COMMON);
    pad(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
    assert(player.rotationRate<0);
    pad(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
    assert(player.rotationRate>0);
    pad(GAMEPAD_BUTTON_LEFT_FACE_DOWN);
    assert(player.isBraking);
    player.direction=0;
    pad(GAMEPAD_BUTTON_LEFT_FACE_UP);
    assert(player.direction==180 && !active(Kind::Scrap));

    const int ammo=GetBombAmmo();
    pad(GAMEPAD_BUTTON_MIDDLE_RIGHT);
    assert(game.pauseMenuOpen);
    pad(face[0]); // Resume with A.
    assert(!game.pauseMenuOpen && GetBombAmmo()==ammo);
    player.life-=5;
    AddScrap(GetNextDraftScrapTarget());
    now+=1;
    pad(GAMEPAD_BUTTON_LEFT_FACE_DOWN);
    pad(face[0]); // Confirm Full Repair with A.
    assert(!game.cardDraftOpen && player.life==player.maxHealth && GetBombAmmo()==ammo);

    // A bomber starts with an ordinary first slot. Passive gear still skips
    // a button and the remaining activations follow acquisition order.
    for (int type : {boilerLance.id,cinderHauler.id,rook.id}) {
        player.SetStarshipType(type);
        game.InitGame();
        assert(binding(Kind::Bomb)==0 && GetBombAmmo()==bomb::standardCapacity);
        frame(KEY_Z);
        assert(player.travelVelocity.x<0 && GetBombAmmo()==bomb::standardCapacity);
        for (auto item : {Kind::Repair,Kind::Shield,Kind::Blades})
            ApplyRunUpgrade(id(item),UpgradeRarity::COMMON);
        assert(rack.count==4 && binding(Kind::Repair)==-1);
        assert(binding(Kind::Shield)==1 && binding(Kind::Blades)==2);
        pad(face[0]);
        assert(GetBombAmmo()==bomb::standardCapacity-1 && !active(Kind::Shield));
        pad(face[1]);
        assert(active(Kind::Shield) && !active(Kind::Blades) && !game.pauseMenuOpen);
        pad(face[2]);
        assert(active(Kind::Blades) && GetBombAmmo()==bomb::standardCapacity-1);
        frame(KEY_ONE);
        assert(GetBombAmmo()==0);
        game.InitGame();
        assert(rack.count==1 && level(Kind::Bomb)==1 && GetBombAmmo()==bomb::standardCapacity);
    }
    player.SetStarshipType(previousShip);
    game.InitGame();
    std::puts("Equipment pickup order, face buttons, keyboard, passive slots and menu isolation passed");
}
