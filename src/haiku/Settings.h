// Copyright 2026, the PowerCode contributors
// SPDX-License-Identifier: MIT
//
// PowerCode's own settings (the window and the last folder), in
// B_USER_SETTINGS_DIRECTORY/PowerCode. OpenCode keeps its own settings.

#ifndef POWERCODE_SETTINGS_H
#define POWERCODE_SETTINGS_H

#include <string>

#include <Rect.h>

struct Settings {
    BRect frame = BRect(100, 80, 1000, 700);
    std::string folder;

    static std::string Directory();   // created if missing
    void Load();
    void Save() const;
};

#endif  // POWERCODE_SETTINGS_H
