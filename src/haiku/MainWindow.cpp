// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT

#include "MainWindow.h"

#include <Alert.h>
#include <Application.h>
#include <Button.h>
#include <Entry.h>
#include <FilePanel.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <Menu.h>
#include <MenuBar.h>
#include <MenuItem.h>
#include <Path.h>
#include <ScrollView.h>
#include <SplitView.h>
#include <StringView.h>
#include <TextView.h>

#include "Messages.h"
#include "Settings.h"

using namespace pc;

namespace {

const rgb_color kHeaderColor = {40, 80, 150, 255};
const rgb_color kToolColor = {90, 90, 90, 255};
const rgb_color kErrorColor = {190, 30, 30, 255};

// The prompt: Enter sends, Shift+Enter starts a new line.
class PromptView : public BTextView {
public:
    explicit PromptView(BMessenger target)
        : BTextView("prompt"), fTarget(target) {}

    virtual void KeyDown(const char* bytes, int32 numBytes)
    {
        if (numBytes == 1 && bytes[0] == B_ENTER
            && (modifiers() & (B_SHIFT_KEY | B_COMMAND_KEY | B_CONTROL_KEY)) == 0) {
            fTarget.SendMessage(kSend);
            return;
        }
        BTextView::KeyDown(bytes, numBytes);
    }

private:
    BMessenger fTarget;
};

std::string Get(BMessage* message, const char* name, int32 index = 0)
{
    const char* value = nullptr;
    message->FindString(name, index, &value);
    return value != nullptr ? value : "";
}

}  // namespace

MainWindow::MainWindow(BRect frame, const std::string& folder)
    :
    BWindow(frame, "PowerAgent", B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS),
    fFolderPanel(nullptr),
    fReady(false),
    fRemote(false),
    fLocalFolder(folder),
    fFolder(folder)
{
    BMenuBar* menuBar = new BMenuBar("menu");
    BMenu* app = new BMenu("PowerAgent");
    app->AddItem(new BMenuItem("About PowerAgent", new BMessage(B_ABOUT_REQUESTED)));
    app->AddSeparatorItem();
    app->AddItem(new BMenuItem("Settings…", new BMessage(kOpenSettings), ','));
    app->AddSeparatorItem();
    app->AddItem(new BMenuItem("Quit", new BMessage(B_QUIT_REQUESTED), 'Q'));
    app->SetTargetForItems(be_app);
    menuBar->AddItem(app);

    BMenu* session = new BMenu("Session");
    session->AddItem(new BMenuItem("New session", new BMessage(kNewSession), 'N'));
    fFolderItem = new BMenuItem("Choose folder…", new BMessage(kOpenFolder), 'O');
    session->AddItem(fFolderItem);
    session->AddSeparatorItem();
    fStopItem = new BMenuItem("Stop the agent", new BMessage(kStop));
    session->AddItem(fStopItem);
    fDeleteItem = new BMenuItem("Delete session…", new BMessage(kDeleteSession));
    session->AddItem(fDeleteItem);
    menuBar->AddItem(session);

    BMenu* edit = new BMenu("Edit");
    edit->AddItem(new BMenuItem("Cut", new BMessage(B_CUT), 'X'));
    edit->AddItem(new BMenuItem("Copy", new BMessage(B_COPY), 'C'));
    edit->AddItem(new BMenuItem("Paste", new BMessage(B_PASTE), 'V'));
    edit->AddSeparatorItem();
    edit->AddItem(new BMenuItem("Select all", new BMessage(B_SELECT_ALL), 'A'));
    menuBar->AddItem(edit);

    fSessionList = new BListView("sessions");
    fSessionList->SetSelectionMessage(new BMessage(kSessionSelected));
    BScrollView* sessionScroll = new BScrollView("sessions scroll", fSessionList, 0,
        false, true);
    sessionScroll->SetExplicitMinSize(BSize(160, B_SIZE_UNSET));
    BButton* newButton = new BButton("New session", new BMessage(kNewSession));

    fFolderView = new BStringView("folder", "");
    fFolderView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
    fFolderView->SetTruncation(B_TRUNCATE_MIDDLE);

    fTranscript = new BTextView("transcript");
    fTranscript->MakeEditable(false);
    fTranscript->SetStylable(true);
    fTranscript->SetWordWrap(true);
    fTranscript->SetInsets(8, 6, 8, 6);
    BScrollView* transcriptScroll = new BScrollView("transcript scroll", fTranscript, 0,
        false, true);

    fPrompt = new PromptView(BMessenger(this));
    fPrompt->SetWordWrap(true);
    fPrompt->SetInsets(4, 3, 4, 3);
    BScrollView* promptScroll = new BScrollView("prompt scroll", fPrompt, 0, false, true);
    font_height fh;
    be_plain_font->GetHeight(&fh);
    float line = ceilf(fh.ascent + fh.descent + fh.leading);
    promptScroll->SetExplicitMinSize(BSize(B_SIZE_UNSET, line * 3 + 12));
    promptScroll->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, line * 3 + 12));

    fSendButton = new BButton("Send", new BMessage(kSend));
    fStopButton = new BButton("Stop", new BMessage(kStop));
    fStatusView = new BStringView("status", "Starting OpenCode…");
    fStatusView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

    BSplitView* split = new BSplitView(B_HORIZONTAL);
    BLayoutBuilder::Split<>(split)
        .AddGroup(B_VERTICAL, B_USE_SMALL_SPACING, 1)
            .Add(sessionScroll)
            .Add(newButton)
        .End()
        .AddGroup(B_VERTICAL, B_USE_SMALL_SPACING, 3)
            .Add(fFolderView)
            .Add(transcriptScroll)
            .AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
                .Add(promptScroll)
                .AddGroup(B_VERTICAL, B_USE_SMALL_SPACING, 0)
                    .Add(fSendButton)
                    .Add(fStopButton)
                    .AddGlue()
                .End()
            .End()
        .End();

    BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
        .Add(menuBar)
        .AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
            .SetInsets(B_USE_WINDOW_SPACING, B_USE_SMALL_SPACING, B_USE_WINDOW_SPACING,
                B_USE_SMALL_SPACING)
            .Add(split)
            .Add(fStatusView)
        .End();

    fSendButton->MakeDefault(false);
    _ShowFolder();
    _UpdateControls();
    fPrompt->MakeFocus(true);
}

MainWindow::~MainWindow()
{
    delete fFolderPanel;
}

bool MainWindow::QuitRequested()
{
    _SaveSettings();
    be_app->PostMessage(B_QUIT_REQUESTED);
    return true;
}

void MainWindow::_SaveSettings()
{
    Settings settings;
    settings.Load();
    settings.frame = Frame();
    settings.folder = fLocalFolder;
    settings.Save();
}

void MainWindow::_UpdateControls()
{
    bool busy = fBusy.count(fSession) > 0;
    fSendButton->SetEnabled(fReady);
    fStopButton->SetEnabled(fReady && busy);
    fStopItem->SetEnabled(fReady && busy);
    fDeleteItem->SetEnabled(fReady && !fSession.empty());
    // A file panel only shows this computer's folders.
    fFolderItem->SetEnabled(!fRemote);
}

void MainWindow::_ShowFolder()
{
    std::string folder = fFolder;
    for (size_t i = 0; i < fSessionIDs.size(); i++) {
        if (fSessionIDs[i] == fSession)
            folder = fSessionFolders[i];
    }
    fFolderView->SetText(("Folder: " + folder).c_str());
}

void MainWindow::_AppendText(const std::string& text, const BFont& font, rgb_color color)
{
    if (text.empty())
        return;
    text_run_array runs;
    runs.count = 1;
    runs.runs[0].offset = 0;
    runs.runs[0].font = font;
    runs.runs[0].color = color;
    fTranscript->Insert(fTranscript->TextLength(), text.c_str(), text.size(), &runs);
}

void MainWindow::_AppendEntry(const Entry& entry, bool first)
{
    BFont bold(be_bold_font);
    BFont plain(be_plain_font);
    BFont fixed(be_fixed_font);
    rgb_color text = ui_color(B_DOCUMENT_TEXT_COLOR);
    std::string gap = first ? "" : "\n\n";
    switch (entry.kind) {
        case Entry::User:
            _AppendText(gap + "You\n", bold, kHeaderColor);
            _AppendText(entry.text, plain, text);
            break;
        case Entry::Assistant:
            _AppendText(gap + "OpenCode\n", bold, kHeaderColor);
            _AppendText(entry.text, plain, text);
            break;
        case Entry::Tool: {
            _AppendText(gap + "▸ " + entry.text, fixed, kToolColor);
            // the first lines of the output; the agent sees all of it
            std::string detail;
            size_t pos = 0;
            int lines = 0;
            while (pos < entry.detail.size() && lines < 12) {
                size_t end = entry.detail.find('\n', pos);
                if (end == std::string::npos)
                    end = entry.detail.size();
                detail += "\n    " + entry.detail.substr(pos, end - pos);
                pos = end + 1;
                lines++;
            }
            if (pos < entry.detail.size())
                detail += "\n    …";
            _AppendText(detail, fixed, kToolColor);
            break;
        }
        case Entry::Error:
            _AppendText(gap + entry.text, bold, kErrorColor);
            break;
    }
}

void MainWindow::_Render()
{
    fTranscript->SetText("");
    for (size_t i = 0; i < fEntries.size(); i++)
        _AppendEntry(fEntries[i], i == 0);
    _ScrollToEnd();
}

void MainWindow::_ScrollToEnd()
{
    fTranscript->ScrollToOffset(fTranscript->TextLength());
}

Entry* MainWindow::_LastAssistant(const std::string& messageID)
{
    if (!fEntries.empty() && fEntries.back().kind == Entry::Assistant
        && fEntries.back().messageID == messageID)
        return &fEntries.back();
    return nullptr;
}

void MainWindow::_SelectSession(const std::string& id)
{
    fSession = id;
    fEntries.clear();
    _Render();
    _ShowFolder();
    _UpdateControls();
    if (!id.empty()) {
        BMessage m(kLoadMessages);
        m.AddString("session", id.c_str());
        fBackend.SendMessage(&m);
    }
    fPrompt->MakeFocus(true);
}

void MainWindow::_Send()
{
    std::string text = fPrompt->Text();
    if (!fReady || text.find_first_not_of(" \t\n") == std::string::npos)
        return;
    BMessage m(kSendPrompt);
    m.AddString("session", fSession.c_str());
    m.AddString("folder", fFolder.c_str());
    m.AddString("text", text.c_str());
    fBackend.SendMessage(&m);
    fPrompt->SetText("");
    Entry e;
    e.kind = Entry::User;
    e.text = text;
    fEntries.push_back(e);
    _AppendEntry(e, fEntries.size() == 1);
    _ScrollToEnd();
}

void MainWindow::_ServerStatus(BMessage* message)
{
    std::string text = Get(message, "text");
    bool wasReady = fReady;
    fReady = message->GetBool("ready", false);
    size_t newline = text.find('\n');
    fStatusView->SetText(text.substr(0, newline).c_str());
    if (message->GetBool("failed", false)) {
        BAlert* alert = new BAlert("PowerAgent", text.c_str(), "OK", nullptr, nullptr,
            B_WIDTH_AS_USUAL, B_STOP_ALERT);
        alert->Go(nullptr);
    }
    if (message->HasBool("remote")) {
        fRemote = message->GetBool("remote", false);
        // New sessions on another computer work in the server's folder.
        fFolder = fRemote ? Get(message, "folder") : fLocalFolder;
        _ShowFolder();
    }
    if (fReady && !wasReady && !fSession.empty())
        _SelectSession(fSession);
    _UpdateControls();
}

void MainWindow::_SessionsLoaded(BMessage* message)
{
    fSessionList->RemoveItems(0, fSessionList->CountItems());
    fSessionIDs.clear();
    fSessionFolders.clear();
    int32 selected = -1;
    for (int32 i = 0;; i++) {
        std::string id = Get(message, "id", i);
        if (id.empty())
            break;
        std::string title = Get(message, "title", i);
        fSessionIDs.push_back(id);
        fSessionFolders.push_back(Get(message, "folder", i));
        fSessionList->AddItem(new BStringItem(title.empty() ? "New session" : title.c_str()));
        if (id == fSession)
            selected = i;
    }
    // Selecting the shown session again must not reload it.
    fSessionList->SetSelectionMessage(nullptr);
    fSessionList->Select(selected);
    fSessionList->SetSelectionMessage(new BMessage(kSessionSelected));
    _ShowFolder();
}

void MainWindow::_MessagesLoaded(BMessage* message)
{
    if (Get(message, "session") != fSession)
        return;
    fEntries.clear();
    int32 kind;
    for (int32 i = 0; message->FindInt32("kind", i, &kind) == B_OK; i++) {
        Entry e;
        e.kind = (Entry::Kind)kind;
        e.text = Get(message, "text", i);
        e.detail = Get(message, "detail", i);
        e.messageID = Get(message, "message", i);
        e.toolID = Get(message, "tool", i);
        fEntries.push_back(e);
    }
    _Render();
}

void MainWindow::_AskPermission(const Permission& p)
{
    if (!fAsked.insert(p.id).second)
        return;
    std::string text = "OpenCode wants to use \"" + p.action + "\":\n\n" + p.resources;
    for (size_t i = 0; i < fSessionIDs.size(); i++) {
        if (fSessionIDs[i] == p.sessionID && fSessionIDs[i] != fSession) {
            BStringItem* item = (BStringItem*)fSessionList->ItemAt(i);
            text += std::string("\n\n(in the session \"") + item->Text() + "\")";
        }
    }
    BAlert* alert = new BAlert("Permission", text.c_str(), "Deny", "Always allow",
        "Allow once", B_WIDTH_AS_USUAL, B_OFFSET_SPACING, B_WARNING_ALERT);
    alert->SetShortcut(0, B_ESCAPE);
    BMessage* reply = new BMessage(kPermissionAnswer);
    reply->AddString("session", p.sessionID.c_str());
    reply->AddString("request", p.id.c_str());
    alert->Go(new BInvoker(reply, this));
}

void MainWindow::_ServerEvent(const Event& e)
{
    bool shown = !e.sessionID.empty() && e.sessionID == fSession;
    switch (e.kind) {
        case Event::SessionsChanged:
            fBackend.SendMessage(kLoadSessions);
            break;
        case Event::Busy:
            fBusy.insert(e.sessionID);
            if (shown)
                fStatusView->SetText("Working…");
            break;
        case Event::Idle:
            fBusy.erase(e.sessionID);
            if (shown) {
                fStatusView->SetText("Ready");
                if (!e.error.empty()) {
                    Entry err;
                    err.kind = Entry::Error;
                    err.text = e.error;
                    fEntries.push_back(err);
                    _AppendEntry(err, fEntries.size() == 1);
                    _ScrollToEnd();
                }
            }
            break;
        case Event::TextDelta:
            if (!shown)
                break;
            if (Entry* last = _LastAssistant(e.messageID)) {
                last->text += e.text;
                _AppendText(e.text, BFont(be_plain_font), ui_color(B_DOCUMENT_TEXT_COLOR));
            } else {
                Entry a;
                a.kind = Entry::Assistant;
                a.messageID = e.messageID;
                a.text = e.text;
                fEntries.push_back(a);
                _AppendEntry(a, fEntries.size() == 1);
            }
            _ScrollToEnd();
            break;
        case Event::TextEnded:
            if (!shown)
                break;
            if (Entry* last = _LastAssistant(e.messageID)) {
                if (last->text != e.text) {
                    last->text = e.text;
                    _Render();
                }
            } else {
                Entry a;
                a.kind = Entry::Assistant;
                a.messageID = e.messageID;
                a.text = e.text;
                fEntries.push_back(a);
                _AppendEntry(a, fEntries.size() == 1);
                _ScrollToEnd();
            }
            break;
        case Event::ToolCalled: {
            if (!shown)
                break;
            Entry t;
            t.kind = Entry::Tool;
            t.messageID = e.messageID;
            t.toolID = e.id;
            t.text = e.text;
            fEntries.push_back(t);
            _AppendEntry(t, fEntries.size() == 1);
            _ScrollToEnd();
            break;
        }
        case Event::ToolInput: {
            if (!shown)
                break;
            Entry* tool = nullptr;
            for (Entry& t : fEntries) {
                if (t.kind == Entry::Tool && t.toolID == e.id)
                    tool = &t;
            }
            if (tool == nullptr) {
                Entry t;
                t.kind = Entry::Tool;
                t.messageID = e.messageID;
                t.toolID = e.id;
                t.text = e.text;
                fEntries.push_back(t);
                _AppendEntry(t, fEntries.size() == 1);
                _ScrollToEnd();
            } else if (tool->text.find(": ") == std::string::npos) {
                tool->text += ": " + e.text;
                _Render();
            }
            break;
        }
        case Event::ToolEnded:
            if (!shown)
                break;
            for (Entry& t : fEntries) {
                if (t.kind == Entry::Tool && t.toolID == e.id) {
                    t.detail = e.error.empty() ? e.detail : e.error;
                    _Render();
                    break;
                }
            }
            break;
        case Event::PermissionAsked:
            _AskPermission(e.permission);
            break;
        default:
            break;
    }
    _UpdateControls();
}

void MainWindow::MessageReceived(BMessage* message)
{
    switch (message->what) {
        case kServerStatus:
            _ServerStatus(message);
            break;
        case kSessionsLoaded:
            _SessionsLoaded(message);
            break;
        case kSetBackend:
            message->FindMessenger("backend", &fBackend);
            fReady = false;
            fBusy.clear();
            fAsked.clear();
            fSessionList->RemoveItems(0, fSessionList->CountItems());
            fSessionIDs.clear();
            fSessionFolders.clear();
            _SelectSession("");
            break;
        case kMessagesLoaded:
            _MessagesLoaded(message);
            break;
        case kSessionCreated:
            fSession = Get(message, "session");
            fBackend.SendMessage(kLoadSessions);
            _UpdateControls();
            break;
        case kServerEvent:
            _ServerEvent(ParseEvent(Get(message, "data")));
            break;
        case kPermissionsLoaded: {
            for (int32 i = 0;; i++) {
                Permission p;
                p.id = Get(message, "request", i);
                if (p.id.empty())
                    break;
                p.sessionID = Get(message, "session", i);
                p.action = Get(message, "action", i);
                p.resources = Get(message, "resources", i);
                _AskPermission(p);
            }
            break;
        }
        case kRequestFailed:
            fStatusView->SetText(Get(message, "text").c_str());
            break;
        case kSessionSelected: {
            int32 index = fSessionList->CurrentSelection();
            if (index >= 0 && index < (int32)fSessionIDs.size()
                && fSessionIDs[index] != fSession)
                _SelectSession(fSessionIDs[index]);
            break;
        }
        case kNewSession:
            fSessionList->DeselectAll();
            _SelectSession("");
            break;
        case kOpenFolder:
            if (fFolderPanel == nullptr) {
                fFolderPanel = new BFilePanel(B_OPEN_PANEL, new BMessenger(this), nullptr,
                    B_DIRECTORY_NODE, false, new BMessage(kFolderChosen));
                fFolderPanel->Window()->SetTitle("PowerAgent: Choose a folder");
                fFolderPanel->SetButtonLabel(B_DEFAULT_BUTTON, "Choose");
            }
            fFolderPanel->Show();
            break;
        case kFolderChosen: {
            entry_ref ref;
            BPath path;
            if (message->FindRef("refs", &ref) == B_OK && path.SetTo(&ref) == B_OK) {
                fFolder = fLocalFolder = path.Path();
                fSessionList->DeselectAll();
                _SelectSession("");
                _SaveSettings();
            }
            break;
        }
        case kSend:
            _Send();
            break;
        case kStop:
            if (!fSession.empty()) {
                BMessage m(kInterrupt);
                m.AddString("session", fSession.c_str());
                fBackend.SendMessage(&m);
            }
            break;
        case kDeleteSession: {
            if (fSession.empty())
                break;
            BAlert* alert = new BAlert("Delete",
                "Delete this session and its conversation? This can't be undone.",
                "Cancel", "Delete", nullptr, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
            alert->SetShortcut(0, B_ESCAPE);
            if (alert->Go() == 1) {
                BMessage m(kDeleteSession);
                m.AddString("session", fSession.c_str());
                fBackend.SendMessage(&m);
                _SelectSession("");
            }
            break;
        }
        case kPermissionAnswer: {
            static const char* kDecisions[] = {"reject", "always", "once"};
            int32 which = message->GetInt32("which", 0);
            BMessage m(kReplyPermission);
            m.AddString("session", Get(message, "session").c_str());
            m.AddString("request", Get(message, "request").c_str());
            m.AddString("decision", kDecisions[which >= 0 && which < 3 ? which : 0]);
            fBackend.SendMessage(&m);
            break;
        }
        default:
            BWindow::MessageReceived(message);
    }
}
