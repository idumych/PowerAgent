// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT
//
// Settings…: start OpenCode on this computer, or connect to an OpenCode
// server elsewhere (needed on Renku arm64, which has no Node.js).

#ifndef POWERAGENT_SETTINGSWINDOW_H
#define POWERAGENT_SETTINGSWINDOW_H

#include <Window.h>

class BRadioButton;
class BTextControl;

class SettingsWindow : public BWindow {
public:
    SettingsWindow(BWindow* parent, bool remote, const char* address, const char* password);
    virtual void MessageReceived(BMessage* message);

private:
    void _Update();

    BRadioButton* fLocal;
    BRadioButton* fRemote;
    BTextControl* fAddress;
    BTextControl* fPassword;
};

#endif  // POWERAGENT_SETTINGSWINDOW_H
