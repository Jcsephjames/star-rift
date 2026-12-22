// The hunt test runs in a temporary directory, so this can exercise the real
// logger and reopen both files without touching a pilot's saved replays.
void checkFlightRecording() {
    enemiesOn = true;
    asteroidsMode = asteroidsOn = wingLeaderChallenge = false;
    player.SetStarshipType(sootMoth.id);
    game.InitGame();
    const auto path = PlaytestLogPath();
    assert(!path.empty());
    auto& enemy = enemies[0];
    const auto id = enemy.spawnId;
    assert(enemy.active && id);
    for (auto& other : enemies) if (&other != &enemy) other.active = false;
    enemy.position = {500,300};
    enemy.health = enemy.maxHealth = 100;
    enemy.enteringScreen = false;
    enemy.direction = 350;
    currentRun.time = .2f;
    SamplePlaytestLog(.2f);

    // One of two primary bolts connects. An unrelated shot also hits the
    // same ship and must not turn the accuracy report into two out of two.
    float ready = 1;
    player.ship.TryAutoFire(ready,.1f,player.pose(),player.shotSpeed,1,600);
    assert(activeLasers.size() == 2);
    RemoveLaser(1);
    activeLasers.emplace_back(enemy.position,Vector2{1,0},600,Vector2{3,9},1,600);
    for (auto& bolt : activeLasers) {
        bolt.previousPosition = {400,300};
        bolt.position = {600,300};
        bolt.direction = {1,0};
    }
    CheckLaserCollisions();
    assert(activeLasers.empty() && enemy.health < 100);
    enemy.position.x = 520;
    enemy.direction = 10;
    player.isBoosting = true;
    currentRun.time = .4f;
    SamplePlaytestLog(.2f);
    player.isBoosting = false;

    // The same slot gets a new ship while the first one's laser is in flight.
    enemy.spawnId = id + 100;
    enemy.position.x = 800;
    currentRun.time = .6f;
    SamplePlaytestLog(.2f);
    for (int i = 0; i < 20001; ++i) LogPlaytestEvent("test");
    currentRun.time = 1200.25f;
    SamplePlaytestLog(.2f);
    currentRun.time = std::nextafter(currentRun.time,1300.f);
    ApplyLoggedDamage("enemy_laser",enemy.ship.name.c_str(),2,2,0,{},id);
    riftGear::rack.enabled = true;
    riftGear::rack.stats[int(riftGear::Kind::Repair)] = {0,12,0,3};
    FinishPlaytestLog("abandoned");
    assert(PlaytestLogPath() == path);

    std::ifstream events(path);
    std::string line;
    std::array<std::string,56> row;
    bool spawn = false, accuracy = false, hit = false, equipment = false, ended = false;
    int hits = 0;
    while (std::getline(events,line)) {
        assert(flightFrames::split(line,row));
        if (row[2] == "enemy_spawn" && row[27] == "0") spawn = row[55] == std::to_string(id);
        if (row[2] == "target_hit" && row[55] == std::to_string(id)) ++hits;
        if (row[2] == "player_hit") hit = row[55] == std::to_string(id);
        if (row[2] == "accuracy") accuracy = row[3] == "primary" && row[5] == "1" && row[6] == "2";
        if (row[2] == "equipment_summary" && row[3] == riftGear::name(riftGear::Kind::Repair))
            equipment = row[5] == "3" && row[7] == "12";
        if (row[2] == "run_end") ended = flightFrames::value(row[0]) == currentRun.time;
        assert(row[2] != "log_limit");
    }
    assert(spawn && accuracy && hit && equipment && ended && hits == 2);
    flightFrames::Track track;
    assert(track.load(path.c_str(),gameWidth,gameHeight));
    assert(track.name(id)==enemy.ship.name && track.name(id+100)==enemy.ship.name);
    assert(track.pilotCount() == 6 && track.pilot(0).time == 0 && track.pilot(5).time == currentRun.time);
    assert(!track.pilot(1).boosting && track.pilot(2).boosting && !track.pilot(3).boosting);
    bool pilot = false, ship = false, stable = false, replacement = false;
    track.visit(.3f,[&](const auto& actor) {
        if (!actor.id) pilot = actor.hull == 1.f;
        if (actor.id == id) ship = std::abs(actor.pos.x * gameWidth - 510) < .01f &&
                                     std::abs(std::remainder(actor.heading,360.f)) < .01f;
    });
    track.visit(.5f,[&](const auto& a) { if (a.id == id) stable = std::abs(a.pos.x*gameWidth-520) < .01f; });
    track.visit(.6f,[&](const auto& a) { if (a.id == id + 100) replacement = true; });
    assert(pilot && ship && stable && replacement);
    passage::FlightRecording recording;
    assert(recording.read(path));
    assert(recording.analysis.shots==2 && recording.analysis.hits==1);
    assert(recording.analysis.equipmentSummary && recording.at(.45f).time==.4f);
    assert(std::abs(recording.analysis.boostSeconds-.2f)<.001f);
    assert(recording.duration()==currentRun.time && !recording.analysis.death.valid);
    const auto dir=passage::exportRecording(recording);
    assert(!dir.empty() && passage::exportRecording(recording)==dir);
    assert(std::filesystem::file_size(dir+"/flight.csv")==std::filesystem::file_size(path));
    assert(std::filesystem::file_size(dir+"/flight.frames.csv")==
           std::filesystem::file_size(flightFrames::fileName(path)));
    assert(std::filesystem::file_size(dir+"/report.txt")>0);
    std::ifstream heat(dir+"/heatmap.csv");
    float seconds=0;
    std::array<std::string,3> cell;
    assert(std::getline(heat,line) && line=="column,row,seconds");
    while (std::getline(heat,line)) {
        assert(flightFrames::split(line,cell));
        seconds+=flightFrames::value(cell[2]);
    }
    assert(std::abs(seconds-recording.duration())<.01f);
    passage::FlightRecording shared;
    assert(shared.read(dir+"/flight.csv") && !shared.frames.empty());
    assert(shared.analysis.shots==2 && shared.analysis.hits==1);
    std::ofstream("truncated.frames.csv") << flightFrames::header << "\n1201,1,0,Ship,1,1,0,0,45,10,10\n";
    assert(!track.load("truncated.csv",gameWidth,gameHeight) && track.empty());
    assert(!track.load("missing.csv",gameWidth,gameHeight) && track.empty());
    std::puts("Black Box recording, long runs, bolt accuracy and stable actor IDs passed");
}
