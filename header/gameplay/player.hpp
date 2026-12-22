#ifndef PLAYER_HPP
#define PLAYER_HPP

#include <raylib.h>
#include <vector>
#include "flightModel.hpp"
#include "arcadeMotion.hpp"
#include "equipment.hpp"
#include "globals.hpp"
#include "ship.hpp"

class Player {
    flight::Roll roll;
    arcade3d::Attitude attitude;
    campaign::ShipSystems arcadeSystems;
    public:
        Vector2 position{};
        Vector2 velocity{};
        Vector2 travelVelocity{}; // Actual propulsion, separate from collision impulses.
        float direction = 0; // Degrees clockwise from north
        int starshipType = 0;
        float radius = 0; // AI spacing and broad-phase rejection only.
        bool bellowY = false;

        Ship ship;

        float timeSinceLastShot;
        float speed; // Speed of the player
        float boost; // Boost speed factor
        float life;
        float maxHealth = 100.0f;
        int damage;
        float damageCooldown = 0.0f; // Physical impact grace. Lasers and blasts ignore it.
        float shotSpeed; // Speed of the shot
        float shotCooldown; // Cooldown time for shooting

        float rotationRate = 0.0f;
        bool isBoosting = false;
        bool isBraking = false;

        flight::hull::Pose pose() const {
            return {ship.type, position, flight::forward(direction), roll, shipStyle};
        }
        
        Player();

        void InitPlayer();
        void RecoverForSurvival();
        campaign::ShipSystems& systems();
        void Update(float deltaTime);
        void Draw(float gameWidth, float gameHeight);

        const char* GetStarshipName(int type) {
            const Ship* selectedShip = GetShipForType(type);
            return selectedShip ? selectedShip->name.c_str() : "Unknown";
        }
        void SetStarshipType(int type);
    
        // maybe Load/Unload textures inside or externally
    };


#endif
