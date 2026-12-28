// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT
//
// PowerAgent's own settings (the window, the last folder, the server), in
// B_USER_SETTINGS_DIRECTORY/PowerAgent. OpenCode keeps its own settings.

#ifndef POWERAGENT_SETTINGS_H
#define POWERAGENT_SETTINGS_H

#include <string>

#include <Rect.h>

struct Settings {
    BRect frame = BRect(100, 80, 1000, 700);
    std::string folder;
    // The server: started here, or one on another computer.
    bool remote = false;
    std::string address = "127.0.0.1:4096";
    std::string password;

    static std::string Directory();   // created if missing
    void Load();
    void Save() const;
};

#endif  // POWERAGENT_SETTINGS_H
