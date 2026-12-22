#pragma once
#include <cstdint>
#include <raylib.h>

class FlightDeck;
namespace campaign { class Command; }

class MainMenu {
public:
    enum class Action { None, Campaign, Arcade, Intro, Quit };

    // The menu owns navigation, but only Command may open or create a campaign.
    bool Load(const campaign::Command& command);
    void IntroFinished() const;
    void RememberSlot(int slot);
    void ReturnFromCampaign(campaign::Command& command);
    Action Update(campaign::Command& command, int width, int height);
    void Draw(campaign::Command& command, FlightDeck& deck, RenderTexture2D canvas, int width, int height);
    void Unload();

private:
    enum Page { Home, Campaigns, Options, Exit, Count };
    Page page = Home;
    int selection[Count]{};
    int recent = -1;
    bool controls = false;
    bool confirmingDelete = false, deleteSelected = false;
    std::uint64_t deleteRevision = 0;
    const char* slotNotice = nullptr;
    int sceneId = -1;
    float transition = 1;
    Rectangle lastFrame{};
    RenderTexture2D previous{};
    struct View;
    View buildView(const campaign::Command& command, int width, int height) const;
    void back();
    void refresh(campaign::Command& command);
};
