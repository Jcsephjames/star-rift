static void TestAcePatrol() {
    for (auto& enemy : enemies) enemy = {};
    auto prepare = [] {
        for (int i = 0; i < acePatrol::count; ++i) {
            auto& ace = enemies[i];
            ace = {};
            ace.active = true;
            ace.aceSlot = i;
            ace.tier = EnemyTier::ELITE;
            ace.position = {200,500};
            ace.direction = 90;
            ace.radius = 24;
            ace.timeSinceLastShot = 2;
        }
    };
    auto step = [](Enemy& ace, float elapsed, float targetX = 1000.f) {
        int shots = 0;
        rift::FighterAI ai{ace,ace.position,200,.5f,[](int low,int) { return low; },
                           [&](float) { ++shots; }};
        acePatrol::update(ace,ai,.1f,{{targetX,500},{},24},elapsed);
        assert(Near(ai.shotCooldown,.5f));
        return shots;
    };

    // From the same starting pose, the lead flies directly in and the
    // flankers bank in opposite directions at the normal 125 degrees/s.
    prepare();
    auto& lead = enemies[0];
    auto& right = enemies[1];
    auto& left = enemies[2];
    for (auto* ace : {&lead,&right,&left}) {
        step(*ace,4);
        assert(ace->position.x > 200 && ace->position.x < 215);
    }
    assert(Near(lead.direction,90) && Near(lead.position.y,500));
    assert(Near(right.direction,102.5f) && right.position.y > 500);
    assert(Near(left.direction,77.5f) && left.position.y < 500);
    step(right,acePatrol::leadSeconds);
    assert(right.playstyle == EnemyPlaystyle::FIRING_RUN);
    assert(std::abs(rift::AngleDifference(102.5f,right.direction)) <= 12.501f);

    // Even with both guns ready, a committed wingman keeps flying its
    // run but waits for clear air. A dead teammate cannot hold it back.
    prepare();
    for (auto* ace : {&lead,&right}) {
        ace->playstyle = EnemyPlaystyle::FIRING_RUN;
        ace->runHeading = 90;
        ace->commitTimer = 1;
    }
    assert(step(lead,4,540) == 1);
    assert(step(right,4,540) == 0);
    assert(right.playstyle == EnemyPlaystyle::FIRING_RUN && right.position.x > 200);
    lead.active = false;
    assert(step(right,4.1f,540) == 1);
    right.active = false;
    step(left,4.2f);
    assert(left.playstyle == EnemyPlaystyle::FIRING_RUN);

    // The firing run must stay smooth when a head-on pass forces a bank.
    prepare();
    bool banked = false;
    for (int i = 0; i < 42; ++i) {
        const float heading = lead.direction;
        step(lead,4.f + .1f*i,540);
        assert(std::abs(rift::AngleDifference(heading,lead.direction)) <= 12.501f);
        banked |= lead.commitTimer > 0 && lead.direction > 110.f;
    }
    assert(banked);
    for (auto& enemy : enemies) enemy = {};
}
