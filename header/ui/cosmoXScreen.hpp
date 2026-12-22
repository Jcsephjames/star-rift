#pragma once
#include <raylib.h>
#include <memory>

namespace hangarPreview { struct DeckScene; }

// The game keeps ownership of the window, audio device and main render target.
class CosmoXScreen {
public:
    CosmoXScreen();
    ~CosmoXScreen();
    CosmoXScreen(const CosmoXScreen&) = delete;
    CosmoXScreen& operator=(const CosmoXScreen&) = delete;

    // Borrow the active berth until the return trip finishes.
    void SetDeck(hangarPreview::DeckScene& deck,bool victory);
    bool Open(int hull);
    // Draw between BeginDrawing and EndDrawing, with native mouse coordinates.
    // A completed return transfer hands control back to the caller.
    bool Frame(int width,int height);
    void Unload();

    void RefreshLook(int hull,const Model& model);
    const char* HullName() const; // Empty when the pilot uses the stock name.
    bool DrawLook(Matrix placement,Vector3 camera,float time,Vector3 padLight) const;

private:
    struct State;
    std::unique_ptr<State> state;
};
