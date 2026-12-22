#pragma once

#include "studio.hpp"
#include "arcadeInput.hpp"
#include <cctype>
#include <string_view>

namespace studio {

// A temporary replacement for the editor panel. Keep the ship in view.
struct Keypad {
    enum class Result { Wait, Done, Cancel };

    void open(bool hex) {
        *this={};
        colour=hex;
    }

    Result update(std::string& buffer,bool& replaceText,int dx,int dy,
                  bool accept,bool back,Pointer& mouse) {
        if (back) return Result::Cancel;
        if (dx) {
            int n=columns(row);
            column=(column+dx+n)%n;
            anchor=(column+.5f)/n;
        }
        if (dy) {
            // Keep the original column when crossing a row of wider keys.
            row=(row+dy+rows())%rows();
            column=int(anchor*columns(row));
        }
        hoverRow=-1;
        for (int r=0;r<rows();++r) for (int c=0;c<columns(r);++c) {
            if (!mouse.hot(rect(r,c))) continue;
            hoverRow=r;
            hoverColumn=c;
            if (mouse.click) {
                row=r;
                column=c;
                anchor=(column+.5f)/columns(row);
                accept=true;
            }
        }
        int action=accept ? key(row,column) : 0;
        if (PadPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT)) action=Done;
        else if (PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) action=Delete;
        else if (!colour && PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP)) action=' ';
        switch (action) {
            case 0: break;
            case Cancel: return Result::Cancel;
            case Done:
                if (!colour || buffer.size()==6) return Result::Done;
                break;
            case Case: lower=!lower; break;
            case Delete:
                if (replaceText) buffer.clear();
                else if (!buffer.empty()) buffer.pop_back();
                replaceText=false;
                break;
            default:
                if (replaceText) buffer.clear();
                replaceText=false;
                if (buffer.size()<limit()) buffer.push_back(char(action));
        }
        return Result::Wait;
    }

    void draw(const std::string& buffer,bool replaceText,const char* title) const {
        DrawRectangle(left,0,width-left,height,panel);
        line(left,0,left,height,border);
        const float y=origin()-111;
        text(title,x,y,26,paper,0,0,w-90);
        text(std::to_string(buffer.size())+" / "+std::to_string(limit()),x+w,y,16,muted,1);
        const bool valid=!colour || buffer.size()==6;
        const bool highlight=replaceText && !buffer.empty();
        box({x,y+32,w,56},ink,mint);
        if (highlight) box({x+6,y+38,w-12,44},selected);
        std::string value=(colour ? "#" : "")+buffer;
        if (!highlight && int(GetTime()*2)%2==0) value+="|";
        text(value,x+15,y+60,22,paper,0,colour ? 3 : 0,w-30);
        for (int r=0;r<rows();++r) for (int c=0;c<columns(r);++c) {
            const Rectangle area=rect(r,c);
            const int action=key(r,c);
            bool focus=r==row && c==column;
            bool hover=r==hoverRow && c==hoverColumn;
            bool disabled=action==Done && !valid;
            bool finish=action==Done && valid;
            Color fill=disabled ? ink : focus ? mint : hover ? border : finish ? selected : raised;
            Color label=disabled ? muted : focus ? ink : finish ? mint : paper;
            box(area,fill,focus ? mint : finish ? mint : border,focus ? 2 : 1);
            const char* caption=action==Case ? (lower ? "ABC" : "abc") :
                                action==' ' ? "Space" : action==Delete ? "Delete" :
                                action==Cancel ? "Cancel" : action==Done ? "Done" : nullptr;
            text(caption ? std::string(caption) : std::string(1,char(action)),
                 area.x+area.width/2,area.y+area.height/2,caption ? 17 : 20,label,.5f);
        }
        const float hintY=origin()+rows()*step+27;
        if (!valid) text("Enter six hex digits",x+w/2,hintY,16,copper,.5f);
        else if (ArcadePad()>=0)
            text(colour ? "X   Delete      B   Cancel      Start   Done" :
                          "X   Delete      Y   Space      Start   Done",x+w/2,hintY,15,muted,.5f);
    }

private:
    enum Action { Case=128, Delete, Cancel, Done };
    static constexpr float x=left+28, w=width-left-56, gap=7, step=59;
    bool colour=false, lower=false;
    int row=0,column=0,hoverRow=-1,hoverColumn=-1;
    float anchor=0;
    int rows() const { return colour ? 5 : 7; }
    unsigned limit() const { return colour ? 6 : 24; }
    float origin() const { return (height-rows()*step)*.5f+53; }
    int columns(int r) const {
        if (colour) return r==4 ? 3 : 4;
        return r==6 ? 2 : r==5 ? 3 : 8;
    }
    Rectangle rect(int r,int c) const {
        const float stride=(w+gap)/columns(r);
        return {x+c*stride,origin()+r*step,stride-gap,step-gap};
    }
    int key(int r,int c) const {
        if (colour) {
            if (r==4) return c==0 ? Cancel : c==1 ? Delete : Done;
            return "0123456789ABCDEF"[r*4+c];
        }
        if (r==6) return c==0 ? Cancel : Done;
        if (r==5) return c==0 ? int(Case) : c==1 ? ' ' : int(Delete);
        constexpr std::string_view keys="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.'_";
        const char ch=keys[r*8+c];
        return lower ? std::tolower(ch) : ch;
    }
};
}
