#include "marketMenu.hpp"
#include "arcadeInput.hpp"
#include "audio.hpp"
#include "campaignStyle.hpp"
#include "scrap.hpp"

namespace campaign {
namespace {
constexpr Rectangle row(int i) { return {40,184.f+144*i,816,130}; }
constexpr Rectangle rate(int i,Trade side) {
    return {side==Trade::Buy ? 500.f : 674.f,row(i).y+28,158,74};
}
constexpr Rectangle less{920,245,60,58}, more{1192,245,60,58}, maximum{1268,245,100,58};
constexpr Rectangle confirm{920,594,448,66};
constexpr Color panel{11,24,31,247}, tile{19,37,44,245};
constexpr Color colours[]{amber,violet,ice};
constexpr const char* sources[]{
    "Collect scrap from downed fighters to buy and upgrade ships.",
    "Harvest Veil Tears or hold mines for research and ship upgrades.",
    "Collect blue shards for research, hull upgrades and bomb bays."
};
static_assert(std::size(colours)==marketGoodCount && std::size(sources)==marketGoodCount);

void resourceIcon(int i,float x,float y) {
    const Vector2 pos{x,y};
    const Color c=colours[i];
    DrawCircleGradient(int(x),int(y),60,Fade(c,.23f),BLANK);
    DrawPoly(pos,6,42,30,ink);
    DrawPolyLinesEx(pos,6,42,30,2,Fade(c,.75f));
    if (i==0) DrawScrapIcon(pos,27,-12,1,marketGoods[i].units);
    else if (i==1) {
        DrawCircleGradient(int(x),int(y),36,Fade(violet,.56f),BLANK);
        DrawTriangle({x+12,y-29},{x-17,y+4},{x+4,y+4},violet);
        DrawTriangle({x-12,y+29},{x+17,y-4},{x-4,y-4},paper);
    } else {
        DrawPoly(pos,4,27,0,ice);
        DrawPoly(pos,4,19,0,{45,120,205,255});
        DrawPoly({x-7,y-8},4,8,0,WHITE);
    }
}
}

bool MarketMenu::update(Profile& p,int vertical,bool click,Vector2 mouse) {
    auto hit=[&](Rectangle r) { return click && CheckCollisionPointRec(mouse,r); };
    int good=(selected+vertical+marketGoodCount)%marketGoodCount;
    Trade next=side;
    if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT))
        next=Trade::Buy;
    if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))
        next=Trade::Sell;
    for (int i=0;i<marketGoodCount;++i) if (hit(row(i))) {
        good=i;
        if (hit(rate(i,Trade::Buy))) next=Trade::Buy;
        if (hit(rate(i,Trade::Sell))) next=Trade::Sell;
    }
    if (good!=selected || next!=side) {
        selected=good;
        side=next;
        lots=1;
        lastLots=0;
        PlaySfx(SfxId::MENU_NAVIGATE);
        return false;
    }
    const int limit=p.maxTrade(selected,side);
    int count=lots;
    if (hit(less) || IsKeyPressed(KEY_Q) || PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1)) --count;
    else if (hit(more) || IsKeyPressed(KEY_E) || PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) ++count;
    else if (hit(maximum) || IsKeyPressed(KEY_X) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) count=limit;
    else if ((hit(confirm) || ConfirmPressed()) && p.trade(selected,side,lots)) {
        lastLots=lots;
        lots=1;
        PlaySfx(SfxId::UPGRADE_SELECT);
        return true;
    }
    count=std::clamp(count,1,std::max(1,limit));
    if (count!=lots) {
        lots=count;
        lastLots=0;
        PlaySfx(SfxId::MENU_NAVIGATE);
    }
    return false;
}

void MarketMenu::draw(const Profile& p) const {
    const Color accent=styleFor(p.faction).accent;
    DrawRectangleRec(equipmentShopButton,accent);
    centre(ArcadePad()>=0 ? PAD_NORTH_TEXT "    Equipment shop" : "M    Equipment shop",697,30,20,ink);
    const auto quote=p.marketQuote(selected,side);
    DrawRectangle(0,84,1440,662,{4,11,19,171});
    label("RESOURCE",60,137,17);
    right("IN STOCK",462,137,17);
    centre("BUY / LOT",579,137,17);
    centre("SELL / LOT",753,137,17);
    for (int i=0;i<marketGoodCount;++i) {
        const auto& offer=marketGoods[i];
        const Rectangle r=row(i);
        const int y=int(r.y);
        const bool active=i==selected;
        DrawRectangleRec(r,active ? tile : panel);
        if (active) {
            DrawRectangleLinesEx(r,2,accent);
            DrawRectangle(40,y,6,130,accent);
        }
        resourceIcon(i,105,r.y+65);
        label(offer.name,167,y+32,27,colours[i]);
        label(TextFormat("%d per lot",offer.units),168,y+76,18,muted);
        const int stock=p.*offer.stock;
        right(TextFormat("%d",stock),462,y+52,stock>=100000000 ? 18 : 23);
        for (Trade direction : {Trade::Buy, Trade::Sell}) {
            const Rectangle cell=rate(i,direction);
            const bool chosen=active && direction==side;
            const int price=offer.price(direction,quote.stations);
            DrawRectangleRec(cell,chosen ? accent : ink);
            if (!chosen) DrawRectangleLinesEx(cell,2,steel);
            const int x=int(cell.x+cell.width/2);
            centre(TextFormat("%d CR",price),x,y+(quote.stations ? 39 : 52),23,chosen ? ink : paper);
            if (quote.stations) {
                const char* bonus=direction==Trade::Buy ? TextFormat("Save %d CR",offer.buy-price) :
                                                         TextFormat("+%d CR bonus",price-offer.sell);
                centre(bonus,x,y+72,15,chosen ? ink : accent);
            }
        }
    }
    DrawRectangle(40,620,816,88,panel);
    label("TRADING STATIONS",64,636,16,accent);
    for (int i=0;i<regionCount;++i)
        DrawRectangle(271+i*17,639,13,12,i<quote.stations ? accent : steel);
    label(TextFormat("%d / %d",quote.stations,regionCount),458,636,16);
    right(quote.stations ? "Bonuses included in prices" : "Capture stations for better prices",832,636,16,muted);
    label(sources[selected],64,672,17);

    const auto& good=marketGoods[selected];
    const bool buy=side==Trade::Buy;
    const int limit=quote.maxLots;
    const int held=p.*good.stock, price=quote.price;
    const int units=lots*good.units, total=lots*price;
    const bool ready=lots<=limit;
    DrawRectangle(888,122,512,586,panel);
    DrawRectangle(888,122,512,4,accent);
    label(TextFormat("%s %s",buy ? "Buy" : "Sell",good.name),918,152,33);
    label("LOTS",920,213,16,muted);
    right(TextFormat("%d available",limit),1368,213,16,muted);
    auto button=[&](Rectangle rect,const char* text,bool enabled,int size) {
        DrawRectangleRec(rect,enabled ? steel : tile);
        centre(text,int(rect.x+rect.width/2),int(rect.y)+(58-size)/2,size,enabled ? paper : muted);
    };
    button(less,"-",lots>1,28);
    centre(TextFormat("%d",lots),1086,259,28);
    button(more,"+",lots<limit,28);
    button(maximum,"MAX",lots<limit,18);
    label("Quantity",920,332,20,muted);
    right(TextFormat("%d %s",units,good.name),1368,330,22,colours[selected]);
    label(buy ? "You pay" : "You earn",920,377,20,muted);
    right(TextFormat("%d CR",total),1368,375,23);
    DrawRectangle(920,426,448,1,steel);
    label("AFTER TRADE",920,451,16,muted);
    label("Credits",920,489,20);
    label(good.name,920,531,20,colours[selected]);
    right(ready ? TextFormat("%d  →  %d",p.credits,p.credits+(buy ? -total : total)) : "—",1368,489,20);
    right(ready ? TextFormat("%d  →  %d",held,held+(buy ? units : -units)) : "—",1368,531,20,colours[selected]);
    const char* action;
    if (ready) action=TextFormat("%s    Confirm %s",ArcadePad()>=0 ? PAD_SOUTH_TEXT : "Enter",buy ? "purchase" : "sale");
    else if (buy && p.credits<total) action=TextFormat("Need %d more CR",total-p.credits);
    else if (!buy && held<units) action=TextFormat("Need %d more %s",units-held,good.name);
    else action=buy ? "Resource storage full" : "Credit limit reached";
    DrawRectangleRec(confirm,ready ? accent : tile);
    centre(action,1144,615,21,ready ? ink : amber);
    if (lastLots)
        centre(TextFormat("%s %d %s for %d CR",buy ? "Bought" : "Sold",lastLots*good.units,
                          good.name,lastLots*price),1144,676,16,accent);
}
}
