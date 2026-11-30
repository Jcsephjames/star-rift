#pragma once
#ifndef HANGAR_HPP
#define HANGAR_HPP

#include "raylib.h"

class Hangar {
    int selectedItem = 0;
public:
    void Update();
    void Draw() const;
};

#endif
