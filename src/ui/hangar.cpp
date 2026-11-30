#include "hangar.hpp"
#include "arcadeInput.hpp"
#include "arcadeText.hpp"
#include "audio.hpp"
#include <algorithm>
#include "globals.hpp"
#include "metaProgression.hpp"
#include <cstdio>

static constexpr int ITEMS_PER_ROW = 4;

static bool ActivateItem(int i) {
    if (IsMetaOwned(i)) return IsMetaCosmetic(i) && TryToggleMetaItem(i);
    return TryPurchaseMetaItem(i);
}

void Hangar::Update() {
    const int old = selectedItem;
    const int rowStart = selectedItem / ITEMS_PER_ROW * ITEMS_PER_ROW;
    const int rowEnd = std::min(rowStart + ITEMS_PER_ROW, int(META_ITEM_COUNT));
    if (PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT)) selectedItem = std::max(rowStart, selectedItem - 1);
    if (PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) selectedItem = std::min(rowEnd - 1, selectedItem + 1);
    if (PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_UP) && selectedItem >= ITEMS_PER_ROW) selectedItem -= ITEMS_PER_ROW;
    if (PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN) && rowEnd < META_ITEM_COUNT)
        selectedItem = std::min(int(META_ITEM_COUNT) - 1, selectedItem + ITEMS_PER_ROW);
    if (old != selectedItem) PlaySfx(SfxId::MENU_NAVIGATE);

    for (int i = 0; i < META_ITEM_COUNT; ++i) {
        if (!IsKeyPressed(KEY_ONE + i)) continue;
        selectedItem = i;
        if (ActivateItem(i)) PlaySfx(SfxId::MENU_CONFIRM);
        return;
    }
    if (PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) && ActivateItem(selectedItem)) PlaySfx(SfxId::MENU_CONFIRM);
}

static void DrawHangarCard(int itemX, int cardY, int cardWidth, int cardHeight, int itemId, bool selected) {
    bool owned = IsMetaOwned(itemId);
    Color bg = owned ? (Color){ 35, 55, 40, 240 } : (Color){ 35, 35, 48, 240 };
    Color border = owned ? LIME : (Color){ 80, 80, 100, 255 };

    DrawRectangle(itemX, cardY, cardWidth, cardHeight, bg);
    DrawRectangleLinesEx({float(itemX), float(cardY), float(cardWidth), float(cardHeight)}, selected ? 3.0f : 1.0f, selected ? GOLD : border);

    char line[128];
    snprintf(line, sizeof(line), "[%d] %s", itemId + 1, GetMetaItemName(itemId));
    DrawText(line, itemX + 12, cardY + 12, 16, owned ? LIME : WHITE);

    DrawText(GetMetaItemDescription(itemId), itemX + 12, cardY + 38, 13, GRAY);

    if (owned) {
        if (IsMetaCosmetic(itemId)) {
            bool enabled = IsMetaEnabled(itemId);
            const char* status = enabled ? "ENABLED" : "DISABLED";
            Color statusColor = enabled ? LIME : (Color){ 140, 140, 150, 255 };
            DrawText(status, itemX + 12, cardY + cardHeight - 50, 15, statusColor);
            DrawText("Press to toggle", itemX + 12, cardY + cardHeight - 32, 13, DARKGRAY);
        } else {
            DrawText("INSTALLED", itemX + 12, cardY + cardHeight - 32, 15, LIME);
        }
    } else {
        snprintf(line, sizeof(line), "Cost: %d credits", GetMetaItemCost(itemId));
        Color costColor = playerCredits >= GetMetaItemCost(itemId)
            ? (Color){ 120, 220, 255, 255 }
            : (Color){ 255, 120, 90, 255 };
        DrawText(line, itemX + 12, cardY + cardHeight - 32, 15, costColor);
    }
}

void Hangar::Draw() const {
    const char* title = "HANGAR";
    const int titleSize = 36;
    DrawText(title, gameWidth / 2 - MeasureText(title, titleSize) / 2, 48, titleSize, (Color){ 210, 170, 110, 255 });

    const char* subtitle = "UPGRADES";
    DrawText(subtitle, gameWidth / 2 - MeasureText(subtitle, 18) / 2, 92, 18, LIGHTGRAY);

    const int panelWidth = 900;
    const int panelHeight = 500;
    const float panelX = (gameWidth - panelWidth) / 2.0f;
    const float panelY = 120.0f;
    const Rectangle panel = { panelX, panelY, (float)panelWidth, (float)panelHeight };

    DrawRectangleRounded(panel, 0.05f, 8, (Color){ 25, 25, 35, 240 });
    DrawRectangleRoundedLines(panel, 0.05f, 8, WHITE);

    DrawCreditsBadge((int)panelX + 24, (int)panelY + 18, 20);

    char hint[96];
    const bool gamepad = ArcadePad() >= 0;
    if (gamepad) snprintf(hint, sizeof(hint), "Stick / D-pad: Browse  |  A: Buy / Toggle  |  B: Menu");
    else snprintf(hint, sizeof(hint), "1-%d: Buy / Toggle  |  Backspace: Menu", META_ITEM_COUNT);
    DrawArcadeText(hint, (int)panelX + panelWidth / 2 - ArcadeWidth(hint, 14) / 2, (int)panelY + 22, 14, LIGHTGRAY);

    const int itemsPerRow = ITEMS_PER_ROW;
    const int cardWidth = 200;
    const int cardHeight = 190;
    const int cardSpacing = 16;
    const int rowSpacing = 16;
    const int numRows = (META_ITEM_COUNT + itemsPerRow - 1) / itemsPerRow;
    const int gridHeight = numRows * cardHeight + (numRows - 1) * rowSpacing;
    const int cardYStart = (int)panelY + 60 + (panelHeight - 60 - gridHeight) / 2;

    for (int i = 0; i < META_ITEM_COUNT; i++) {
        int row = i / itemsPerRow;
        int col = i % itemsPerRow;
        int itemsInRow = itemsPerRow;
        if (row == numRows - 1) {
            int remainder = META_ITEM_COUNT % itemsPerRow;
            if (remainder != 0) itemsInRow = remainder;
        }

        int rowWidth = itemsInRow * cardWidth + (itemsInRow - 1) * cardSpacing;
        int rowStartX = (int)panelX + panelWidth / 2 - rowWidth / 2;
        int itemX = rowStartX + col * (cardWidth + cardSpacing);
        int cardY = cardYStart + row * (cardHeight + rowSpacing);

        DrawHangarCard(itemX, cardY, cardWidth, cardHeight, i, gamepad && i == selectedItem);
    }
}
