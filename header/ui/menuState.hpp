#pragma once
#include "savePaths.hpp"
#include <fstream>
#include <string>
#include <sys/stat.h>

// Menu preferences are independent of both save formats. A value of zero means
// the opening has been seen, but no campaign has been played yet.
namespace menuState {
inline const std::string path=std::string(savePaths::directory)+"menu_state.txt";

inline bool load(int& recent) {
    int stored;
    if (!savePaths::recover(path.c_str()) || !(std::ifstream(path)>>stored)) return false;
    recent=stored>0 ? stored-1 : -1;
    return true;
}
inline void save(int recent) {
    const std::string tmp=path+".tmp";
    std::ofstream out(tmp);
    out<<recent+1<<'\n';
    out.close();
    if (out) savePaths::replace(tmp.c_str(),path.c_str());
}

// Existing installations have no last-played marker. Pick the newest readable
// campaign once, including the original slot-one save when applicable.
inline long long modified(int slot) {
    struct stat info{};
    const std::string name=savePaths::slot(slot);
    if (stat(name.c_str(),&info)!=0 && slot==0)
        stat(savePaths::legacy.c_str(),&info);
    return info.st_mtime;
}
}
