// Exercise the live spawn, damage and contact paths with no graphics context.
static void TestFieldEvents() {
    const bool wasRocks=asteroidsOn, wasEnemies=enemiesOn, wasMuted=audioMuted;
    const bool wasChallenge=wingLeaderChallenge, wasSprint=asteroidsMode;
    const float savedClock=asteroidSpawnTimer;
    audioMuted=asteroidsOn=enemiesOn=true;
    wingLeaderChallenge=asteroidsMode=game.gameOver=false;
    InitShips();
    InitRunModifiers();
    riftGear::reset(false);
    InitEffects();
    InitScrapPickups();
    InitFleet(empire);
    for (auto& ship:enemies) ship={};
    player.SetStarshipType(campaign::kestrel.id);
    player.InitPlayer();
    player.position={960,540};
    SetRandomSeed(106);

    // Both events stream in from a single, randomly chosen edge. Neither
    // the first group nor a later arrival can start inside the playfield.
    auto checkEntry=[](const Asteroid& body) {
        assert(body.active && !body.inPlay() && !body.wraps());
        assert(Vector2DotProduct(Vector2Normalize(body.velocity),fieldDirection)>.99f);
        const bool x=HorizontalField();
        const float along=x ? body.position.x : body.position.y;
        const float across=x ? body.position.y : body.position.x;
        assert(across>body.radius && across<(x ? gameHeight : gameWidth)-body.radius);
        const bool positive=(x ? fieldDirection.x : fieldDirection.y)>0;
        assert(positive ? along < -body.radius : along > (x ? gameWidth : gameHeight)+body.radius);
        return (x ? 0 : 2)+int(positive);
    };
    const float startHull=player.life;
    player.life=0; // Observe a full set of paths without intercepting any charges.
    for (auto event:{WaveEvent::MeteorStorm,WaveEvent::Graveyard}) {
        std::set<int> edges;
        for (int round=0;round<64;++round) {
            for (auto& body:asteroids) body={}; // Each sample starts with an empty arena.
            StartWaveEvent(event);
            const int opening=CountActiveAsteroids();
            assert(opening>0 && opening<=3);
            for (auto& body:asteroids) if (body.active) {
                edges.insert(checkEntry(body));
                if (event==WaveEvent::MeteorStorm) {
                    assert(body.kind==AsteroidKind::Meteor && Vector2Length(body.velocity)>=289);
                } else {
                    assert(body.kind==AsteroidKind::Wreck && Vector2Length(body.velocity)<70);
                }
                const auto start=body.position;
                AsteroidUpdate(&body,.016f);
                assert(Vector2Distance(start,body.position)<7);
            }
            // Advance the field for a few seconds and inspect each new body
            // before movement. A crossing cannot teleport back to its start.
            int newArrivals=0, bombs=0;
            for (int step=0;step<60;++step) {
                bool before[MAX_ASTEROIDS];
                for (int i=0;i<MAX_ASTEROIDS;++i) before[i]=asteroids[i].active;
                AsteroidSpawnTimer(.1f);
                for (int i=0;i<MAX_ASTEROIDS;++i) {
                    auto& body=asteroids[i];
                    if (!body.active) continue;
                    if (!before[i]) {
                        checkEntry(body);
                        ++newArrivals;
                        if (body.kind==AsteroidKind::Core) {
                            assert(body.radius<16 && Vector2Length(body.velocity)>250);
                            ++bombs;
                        }
                    }
                    const auto prev=body.position;
                    AsteroidUpdate(&body,.1f);
                    assert(Vector2Distance(prev,body.position)<40);
                }
            }
            assert(newArrivals>0 && (event==WaveEvent::MeteorStorm || bombs>0));
        }
        assert(edges.size()==4);
    }
    player.life=startHull;
    for (auto& body:asteroids) body={};

    StartWaveEvent(WaveEvent::MeteorStorm);
    const int large=0;
    assert(asteroids[large].active && asteroids[large].size==LARGE);
    AsteroidUpdate(&asteroids[large],1.f);
    assert(asteroids[large].inPlay());
    // Even a full wave must allow both child fragments to replace the parent.
    while (CanSpawnRiftAsteroid(SMALL)) {
        const int slot=AddAsteroidAt({10,10},{},SMALL,0);
        assert(slot>=0);
        if (slot<0) break;
    }
    const auto parent=asteroids[large];
    const int load=GetRiftAsteroidLoad(), count=CountActiveAsteroids();
    Laser bolt(parent.position,{1,0},500,{2,8},100,700);
    HitRock(large,bolt,0);
    assert(!asteroids[large].active && CountActiveAsteroids()==count+1 && GetRiftAsteroidLoad()==load);
    const auto* scrap=NearestScrapPickup(parent.position,5);
    assert(scrap && scrap->amount==GetAsteroidScrapDrop(LARGE));
    assert(Vector2Distance(scrap->velocity,Vector2Scale(parent.velocity,.35f))<.01f);
    UpdateScrapPickups(.1f);
    assert(scrap->active && Vector2DotProduct(Vector2Subtract(scrap->position,parent.position),parent.velocity)>0);
    SpawnScrapPickup({gameWidth-1.f,300.f},11,{105.f,0},"asteroid","Meteor");
    const auto* edgeDrop=NearestScrapPickup({gameWidth-1.f,300.f},2.f);
    UpdateScrapPickups(.03f);
    assert(edgeDrop && edgeDrop->active && edgeDrop->position.x<5 && edgeDrop->velocity.x>0);
    int fragments=0;
    for (auto& piece:asteroids) {
        if (!piece.active || piece.kind!=AsteroidKind::Meteor || piece.size!=MEDIUM ||
            Vector2Distance(piece.position,parent.position)>parent.radius) continue;
        assert(Vector2DotProduct(piece.velocity,parent.velocity)>0);
        ++fragments;
    }
    assert(fragments==2);
    auto deflected=parent;
    deflected.velocity=Vector2Scale(fieldDirection,-500.f);
    ConstrainFieldDrift(deflected);
    assert(Vector2DotProduct(deflected.velocity,fieldDirection)>190);
    // A small charge crosses once, with no sprite, laser hit or damage
    // mirrored onto the opposite edge. It can be shot as soon as it enters.
    StartWaveEvent(WaveEvent::Graveyard);
    for (auto& body:asteroids) body={};
    auto& first=asteroids[0];
    auto& next=asteroids[1];
    first=CreateAsteroid({-38,400},{320,0},0,0,SMALL,0,1);
    first.radius=coreRadius;
    first.kind=AsteroidKind::Core;
    const auto bombBody=first;
    player.position={gameWidth-8.f,400};
    float hp=player.life;
    CheckAsteroidPlayerCollisions(.016f);
    assert(first.active && !first.inPlay() && player.life==hp);
    AsteroidUpdate(&first,.15f);
    assert(first.position.x>0 && first.position.x<10 && first.inPlay());
    CheckAsteroidPlayerCollisions(.016f);
    assert(first.active && player.life==hp);
    Laser seam({gameWidth-50.f,400},{1,0},500,{1,4},2,200);
    seam.Update(.1f);
    float entry=2;
    assert(NearestRock(seam,entry)<0);
    Laser atBow({50,400},{-1,0},500,{1,4},2,200);
    atBow.Update(.1f);
    assert(NearestRock(atBow,entry)==0 && entry<1);
    HitRock(0,atBow,entry);
    assert(!first.active && player.life==hp);

    first=bombBody;
    player.position={900,600};
    for (int i=0;i<100 && first.active;++i) {
        const float x=first.position.x;
        AsteroidUpdate(&first,.1f);
        assert(first.position.x>x);
    }
    assert(!first.active && first.position.x>gameWidth);

    // Impact is immediate, including during a frame long enough to pass
    // through a ship. The blast stays at the first contact point.
    first=bombBody;
    first.position={player.position.x-100,player.position.y};
    AsteroidUpdate(&first,.7f);
    assert(!first.active && player.life<hp && first.position.x<player.position.x);
    first=bombBody;
    first.position=player.position;
    hp=player.life;
    CheckAsteroidPlayerCollisions(.016f);
    assert(!first.active && player.life<hp);

    // A shot can set off a neighbouring charge and blow a hole in the wrecks.
    first=bombBody;
    first.position={500,400};
    next=bombBody;
    next.position={580,400};
    auto& plate=asteroids[2];
    plate=CreateAsteroid({661,400},{50,0},0,0,MEDIUM,0,20);
    plate.kind=AsteroidKind::Wreck;
    HitRock(0,bolt,0);
    assert(!first.active && !next.active && !plate.active);

    // Contact with a wreck detonates a charge instead of swapping velocities.
    first=bombBody;
    first.position={500,400};
    plate.active=true;
    plate.health=20;
    plate.position={570,400};
    CheckAsteroidAsteroidCollisions();
    AsteroidUpdate(&first,.3f);
    assert(!first.active && !plate.active && Near(plate.velocity.x,50));

    // Enemy fire can trigger a chain, without awarding kills to the player.
    InitBombs();
    first=bombBody;
    first.position={215,400};
    next=bombBody;
    next.position={300,400};
    auto& bomber=enemies[0];
    bomber={};
    bomber.active=true;
    bomber.ship=TieBomberShip;
    bomber.position={100,400};
    bomber.direction=270;
    bomber.health=bomber.maxHealth=10;
    bomber.radius=bomber.pose().radius();
    bomber.bombs.ammo=1;
    player.position={260,400};
    player.travelVelocity={-100,0};
    UpdateBombs(0);
    assert(!bomber.bombs.ammo);
    bomber.position={350,400};
    player.position={900,600};
    const int kills=currentRun.kills;
    UpdateBombs(bomb::fuse+.01f);
    assert(!first.active && !next.active && !bomber.active && currentRun.kills==kills);
    InitBombs();
    StartWaveEvent(WaveEvent::None);
    assert(!CountActiveAsteroids() && !DirectionalField());

    // The original asteroid field carries ordinary rocks between waves.
    assert(AddAsteroidAt({500,500},{100,0},MEDIUM,0)==0);
    StartWaveEvent(WaveEvent::AsteroidField);
    assert(asteroids[0].active && GetRiftAsteroidCap()==RIFT_ASTEROID_FIELD_MAX);
    StartWaveEvent(WaveEvent::MeteorStorm);
    auto& ordinary=asteroids[0];
    assert(ordinary.inPlay() && !ordinary.wraps() && ordinary.position.x==500);
    AsteroidUpdate(&ordinary,1.f);
    assert(Near(ordinary.position.x,590));
    AsteroidUpdate(&ordinary,17.f);
    assert(!ordinary.active && ordinary.position.x>gameWidth);

    // A new stream has its own heading and allowance. An old meteor still
    // takes damage and produces scrap and fragments on its original course.
    auto& meteor=asteroids[1];
    assert(meteor.active && meteor.kind==AsteroidKind::Meteor && meteor.size==LARGE);
    meteor.position={650,350};
    const auto heading=fieldDirection, velocity=meteor.velocity;
    StartWaveEvent(WaveEvent::Graveyard);
    assert(meteor.inPlay() && meteor.leaving && Vector2Equals(meteor.velocity,velocity));
    assert(Vector2Equals(meteor.position,{650,350}));
    const int newLoad=GetRiftAsteroidLoad();
    assert(newLoad>0);
    InitScrapPickups();
    HitRock(1,bolt,0);
    assert(!meteor.active && NearestScrapPickup({650,350},5));
    int children=0;
    for (auto& body:asteroids) {
        if (!body.active || body.kind!=AsteroidKind::Meteor || !body.inPlay()) continue;
        assert(body.leaving && Vector2Equals(body.driftDirection,heading));
        auto bounced=body;
        bounced.velocity=Vector2Scale(heading,-300);
        ConstrainFieldDrift(bounced);
        assert(Vector2DotProduct(heading,bounced.velocity)>190);
        ++children;
    }
    assert(children==2 && GetRiftAsteroidLoad()==newLoad);

    // Cross the actual countdown into a boss wave with a moving bomb and
    // wreck on screen. No replacements, no lost collision or damage state.
    BeginWave(4);
    for (auto& body:asteroids) body={};
    StartWaveEvent(WaveEvent::Graveyard);
    assert(first.active && first.kind==AsteroidKind::Wreck);
    first.position={350,250};
    first.velocity={50,0};
    first.health=9;
    next=bombBody;
    next.position={700,600};
    player.position={800,600};
    player.life=100;
    UpdateWaves(GetWaveTimeRemaining());
    assert(GetEnemyWave()==5 && BossIncoming() && !DirectionalField());
    assert(first.inPlay() && next.inPlay() && first.health==9 && first.position.x==350);
    assert(first.leaving && next.leaving && GetRiftAsteroidLoad()==0);
    AsteroidUpdate(&next,.5f);
    assert(!next.active && player.life<100);
    AsteroidUpdate(&first,1.f);
    assert(first.inPlay() && Near(first.position.x,395));
    AsteroidSpawnTimer(3.f);
    for (const auto& body:asteroids)
        assert(!body.active || body.leaving || body.kind==AsteroidKind::Rock);
    first.position.x=gameWidth-1.f;
    AsteroidUpdate(&first,.1f);
    assert(first.active && first.inPlay() && first.position.x>gameWidth);
    AsteroidUpdate(&first,3.f);
    assert(!first.active && first.position.x>gameWidth+first.radius);

    // Restarting a run still discards the entire old arena.
    StartWaveEvent(WaveEvent::MeteorStorm);
    asteroidsMode=true;
    InitAsteroids();
    assert(CountActiveAsteroids()==1 && asteroids[0].kind==AsteroidKind::Rock);
    StartWaveEvent(WaveEvent::None);
    for (auto& rock:asteroids) rock={};
    InitScrapPickups();
    InitEffects();
    asteroidSpawnTimer=savedClock;
    asteroidsMode=wasSprint;
    puts("Field entry, live wave transitions, meteor fragments and impact bombs passed");
    wingLeaderChallenge=wasChallenge;
    audioMuted=wasMuted;
    enemiesOn=wasEnemies;
    asteroidsOn=wasRocks;
}
