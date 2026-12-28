// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT

#ifndef POWERAGENT_MAINWINDOW_H
#define POWERAGENT_MAINWINDOW_H

#include <set>
#include <string>
#include <vector>

#include <Messenger.h>
#include <Window.h>

#include "Api.h"

class BButton;
class BFilePanel;
class BListView;
class BMenuItem;
class BStringView;
class BTextView;

class MainWindow : public BWindow {
public:
    MainWindow(BRect frame, const std::string& folder);
    virtual ~MainWindow();

    virtual void MessageReceived(BMessage* message);
    virtual bool QuitRequested();

private:
    void _ServerStatus(BMessage* message);
    void _SessionsLoaded(BMessage* message);
    void _MessagesLoaded(BMessage* message);
    void _ServerEvent(const pc::Event& event);
    void _AskPermission(const pc::Permission& permission);
    void _Send();
    void _SelectSession(const std::string& id);
    void _ShowFolder();
    void _UpdateControls();
    void _SaveSettings();

    void _Render();
    void _AppendEntry(const pc::Entry& entry, bool first);
    void _AppendText(const std::string& text, const BFont& font, rgb_color color);
    void _ScrollToEnd();
    pc::Entry* _LastAssistant(const std::string& messageID);

    BMessenger fBackend;
    BListView* fSessionList;
    BTextView* fTranscript;
    BTextView* fPrompt;
    BButton* fSendButton;
    BButton* fStopButton;
    BStringView* fFolderView;
    BStringView* fStatusView;
    BMenuItem* fDeleteItem;
    BMenuItem* fFolderItem;
    BMenuItem* fStopItem;
    BFilePanel* fFolderPanel;

    bool fReady;
    bool fRemote;                 // the server is on another computer
    std::string fLocalFolder;     // fFolder while the server is local
    std::string fFolder;          // where new sessions work
    std::string fSession;         // the session shown, "" for a new one
    std::vector<std::string> fSessionIDs;
    std::vector<std::string> fSessionFolders;
    std::vector<pc::Entry> fEntries;
    std::set<std::string> fBusy;  // sessions the agent is working in
    std::set<std::string> fAsked; // permission requests already shown
};

#endif  // POWERAGENT_MAINWINDOW_H
