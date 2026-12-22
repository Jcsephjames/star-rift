#pragma once
#include "cardDraft.hpp"
#include "riftEquipment.hpp"

struct RiftCaptain;

namespace riftGear {
enum class CapturePage { Offer, Replace, Salvage };
struct Capture {
    const RiftCaptain* leader = nullptr;
    Kind item{};
    int wave = 0;
    int upgrades = 0;
    CapturePage page = CapturePage::Offer;
    int selection = 0;
    double openedAt = 0;
    std::array<DraftCard, CARD_DRAFT_COUNT> rewards{};
    int rewardCount = 0;
};
extern Capture capture;

void resetCaptures();
void offerCapture(int wave, const RiftCaptain& leader);
void openPendingCapture();
bool captureOpen();
bool phaseOffered();
void chooseCapture(int index);
void backCapture();
int captureRank();
int captureBinding(int slot);
const char* captureDescription(Kind type);
void updateCapture();
void drawCapture();
}
