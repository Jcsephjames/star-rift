void checkRaiderAsteroids() {
    const float interval=asteroidSpawnInterval;
    startRaiderHunt(Profile{});
    assert(asteroidsOn && !asteroidsMode && CountActiveAsteroids()==0);
    AsteroidSpawnTimer(9.f);
    assert(!CountActiveAsteroids());
    AsteroidSpawnTimer(1.f);
    assert(CountActiveAsteroids()==1);
    auto& rock=asteroids[0];
    auto& wing=raiderFlight().wings.front().ship;
    assert(rock.size!=LARGE && Vector2Length(ContactOffset(rock.position,wing.pos))>=270.f);
    assert(Vector2Length(ContactOffset(rock.position,player.position))>=270.f);

    // The first bolt crosses the whole rock. The resulting scrap is collected
    // through the normal draft meter and the separate Hunt hold.
    rock.position={500,400};
    const int drop=GetAsteroidScrapDrop(rock.size);
    activeLasers.emplace_back(Vector2{500,300},Vector2{0,1},600,Vector2{5,10},100,800,false);
    UpdateLasers(.35f);
    CheckLaserCollisions();
    assert(activeLasers.empty() && !CountActiveAsteroids());
    wing.pos=rock.position;
    UpdateScrapPickups(.01f);
    assert(raiderFlight().scrap==drop && currentRun.draftScrap==drop && !currentRun.kills);
    AsteroidSpawnTimer(21.f);
    assert(!CountActiveAsteroids());
    AsteroidSpawnTimer(1.f);
    assert(CountActiveAsteroids()==1);
    rock.age=18.f;
    AsteroidSpawnTimer(.1f);
    assert(!CountActiveAsteroids());

    // Reset the same overlap to verify independent first contacts even while
    // projectile protection is active. A held contact cannot keep mining a rock.
    const Vector2 edge{gameWidth-6.f,200};
    const Vector2 across{7,200};
    const int index=AddAsteroidAt(edge,{150,0},MEDIUM,0);
    assert(index==0);
    assert(AsteroidOverlapsCircle(rock,across,10));
    const float intact=rock.health;
    activeLasers.emplace_back(Vector2{2,100},Vector2{0,1},600,Vector2{5,10},1,800,false);
    UpdateLasers(.35f);
    CheckLaserCollisions();
    assert(activeLasers.empty() && rock.health==intact-1);
    rock.health=500;
    wing.hit=1;
    wing.pos=across;
    CheckAsteroidPlayerCollisions(.01f);
    assert(wing.hp<wing.maxHp && wing.recoil.x>0 && rock.health<500);
    const auto hp=wing.hp;
    const auto remaining=rock.health;
    wing.pos=across;
    wing.recoil={};
    rock.position=edge;
    rock.velocity={150,0};
    CheckAsteroidPlayerCollisions(.01f);
    assert(wing.hp==hp && rock.health==remaining);
    wing.pos={600,400};
    player.position=across;
    player.damageCooldown=1;
    player.travelVelocity=player.velocity={};
    rock.position=edge;
    rock.velocity={150,0};
    CheckAsteroidPlayerCollisions(.01f);
    assert(player.life<player.maxHealth && player.velocity.x>0 && rock.health<remaining);

    // Even a fresh contact cannot mine a rock for free during impact recovery.
    const float afterCrash=rock.health, hull=player.life;
    rock.touchingPlayer=false;
    rock.position=edge;
    rock.velocity={150,0};
    player.position=across;
    player.velocity={};
    CheckAsteroidPlayerCollisions(.01f);
    assert(player.velocity.x>0 && player.life==hull && rock.health==afterCrash);

    auto& raider=enemies[0];
    raider.active=true;
    raider.ship=TieFighterShip;
    raider.position=across;
    raider.health=1;
    rock.position=edge;
    rock.velocity={150,0};
    CheckAsteroidEnemyCollisions(.01f);
    assert(!raider.active && !currentRun.kills);
    DamageAsteroidWithBomb(index,1000);
    assert(!CountActiveAsteroids() && !GetAsteroidsCleared() && !game.victory);
    // The wing's armed charge must reach the wrapped copy, too.
    assert(AddAsteroidAt(edge,{},SMALL,0)==index);
    auto& rack=raiderFlight().wings.front().rack;
    assert(rack.drop(across));
    UpdateEscortBombs(rack,bomb::armTime);
    assert(rack.active.empty() && !CountActiveAsteroids());
    endRaiderHunt(true);
    assert(asteroidSpawnInterval==interval);
}
