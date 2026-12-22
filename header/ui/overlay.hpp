#pragma once

class Player;

void DrawGameOverlay(const Player& player, float life, float boost, bool isStalled,
                     int score, int totalScrap, float time);
