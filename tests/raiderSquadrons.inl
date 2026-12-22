// Compare a crew that clears groups immediately with a starter crew that
// leaves every raider alive. Run only enemy updates to isolate the wave clock.
void checkRaiderSquadrons() {
    for (bool clear : {false,true}) {
        Profile p;
        if (clear) {
            p.faction=Faction::Outcasts;
            p.berths[2]={2,1};
            p.berths[3]={3,2};
            p.pilots[1].hired=p.pilots[2].hired=true;
        }
        startRaiderHunt(p);
        assert(!CountActiveEnemies() && IncomingRaiderCount()==(clear ? 3 : 2));
        int groups[RAIDER_HUNT_WAVES]{}, largest=0, warned=0, lastLaunch=-1000;
        bool captain=false, rare=false, elite=false;
        for (int tick=0;tick<80*60 && !captain;++tick) {
            const int incoming=IncomingRaiderCount();
            if (incoming) ++warned;
            const int before=CountActiveEnemies();
            EnemyUpdateLoop(GetFrameTime());
            assert(!IsAsteroidFieldWave());
            const int count=CountActiveEnemies();
            assert(count<=(clear ? 10 : 8));
            if (count>before) {
                assert(count-before==incoming && incoming>=2 && incoming<=6);
                assert(!IncomingRaiderCount() && warned>=88);
                const int wave=GetEnemyWave();
                captain=GetRiftEncounterStatus().boss!=nullptr;
                if (captain) {
                    assert(wave==RAIDER_HUNT_WAVES+1 && warned>=178);
                    assert(count==raiderWingCount()+2);
                } else {
                    assert(tick-lastLaunch>=4*60);
                    lastLaunch=tick;
                    ++groups[wave-1];
                    largest=std::max(largest,incoming);
                }
                warned=0;
                int armed=0, repairs=0;
                if (clear) for (const auto& e:enemies) if (e.active) {
                    assert(e.enteringScreen && e.direction==enemies[0].direction);
                    assert((e.position.x<0)==(enemies[0].position.x<0));
                    assert(e.position.y>0 && e.position.y<gameHeight);
                    armed += e.bombs.ammo>0;
                    repairs += e.healthDrop>0;
                    if (e.tier==EnemyTier::GRUNT) {
                        if (wave==1) assert(e.maxHealth==12);
                        if (wave==5) assert(e.maxHealth==18);
                    }
                    rare |= e.tier==EnemyTier::RARE;
                    elite |= e.tier==EnemyTier::ELITE;
                }
                if (clear) assert(armed>=1 && armed<=3 && armed<count);
                if (clear && !captain) assert(repairs==(count+1)/2+(count==6));
            }
            if (clear && count && enemies[0].formationTime<.05f) {
                for (auto& e:enemies) if (e.active) {
                    assert(!e.enteringScreen && e.direction==enemies[0].direction);
                    assert(std::abs(e.velocity.x-enemies[0].velocity.x)<1.f);
                    e.active=false;
                }
            }
            // Keep survivors away from the player so collisions cannot free slots.
            if (!clear) for (int i=0;i<MAX_ENEMIES;++i)
                if (enemies[i].active) enemies[i].position.x=-400.f-180.f*i;
        }
        assert(captain && groups[0]==2);
        if (clear) {
            assert(largest==6 && rare && elite);
            for (int wave=1;wave<RAIDER_HUNT_WAVES;++wave) assert(groups[wave]==3);
        } else assert(!groups[1]);
        endRaiderHunt(true);
        assert(!IncomingRaiderCount());
    }
}
