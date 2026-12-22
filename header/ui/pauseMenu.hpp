#pragma once
#ifndef PAUSE_MENU_HPP
#define PAUSE_MENU_HPP

#include <raylib.h>

void InitPauseMenu();
void OpenPauseMenu();
void UpdatePauseMenu();
void DrawPauseMenu();
void DrawCombatBreakdown();

// Pause and the run summary share one-dimensional actions in UI coordinates.
bool UpdateRunActions(int& selection, int count, Rectangle (*bounds)(int index, int count));

#endif
