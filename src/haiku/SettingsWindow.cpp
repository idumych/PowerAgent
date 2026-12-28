// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT

#include "SettingsWindow.h"

#include <Application.h>
#include <Button.h>
#include <LayoutBuilder.h>
#include <RadioButton.h>
#include <StringView.h>
#include <TextControl.h>

#include "Messages.h"

namespace {
const uint32 kModeChanged = 'mode';
const uint32 kSave = 'save';
}

SettingsWindow::SettingsWindow(BWindow* parent, bool remote, const char* address,
    const char* password)
    :
    BWindow(BRect(0, 0, 100, 100), "PowerAgent settings", B_FLOATING_WINDOW_LOOK,
        B_MODAL_SUBSET_WINDOW_FEEL,
        B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE)
{
    AddToSubset(parent);
    fLocal = new BRadioButton("Start OpenCode on this computer", new BMessage(kModeChanged));
    fRemote = new BRadioButton("Connect to an OpenCode server", new BMessage(kModeChanged));
    fAddress = new BTextControl("Address:", address, nullptr);
    fPassword = new BTextControl("Password:", password, nullptr);
    fPassword->TextView()->HideTyping(true);
    BStringView* hint = new BStringView("hint",
        "On the server: OPENCODE_SERVER_PASSWORD=… opencode serve --hostname 0.0.0.0 --port 4096");
    hint->SetFont(be_fixed_font);
    hint->SetFontSize(be_plain_font->Size() - 1);
    BButton* cancel = new BButton("Cancel", new BMessage(B_QUIT_REQUESTED));
    BButton* save = new BButton("Save", new BMessage(kSave));

    BLayoutBuilder::Group<>(this, B_VERTICAL)
        .SetInsets(B_USE_WINDOW_SPACING)
        .Add(fLocal)
        .Add(fRemote)
        .AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
            .SetInsets(B_USE_ITEM_INSETS, 0, 0, 0)
            .AddTextControl(fAddress, 0, 0)
            .AddTextControl(fPassword, 0, 1)
        .End()
        .Add(hint)
        .AddGroup(B_HORIZONTAL)
            .AddGlue()
            .Add(cancel)
            .Add(save)
        .End();

    (remote ? fRemote : fLocal)->SetValue(B_CONTROL_ON);
    save->MakeDefault(true);
    _Update();
    CenterIn(parent->Frame());
}

void SettingsWindow::_Update()
{
    bool remote = fRemote->Value() == B_CONTROL_ON;
    fAddress->SetEnabled(remote);
    fPassword->SetEnabled(remote);
}

void SettingsWindow::MessageReceived(BMessage* message)
{
    switch (message->what) {
        case kModeChanged:
            _Update();
            break;
        case kSave: {
            BMessage changed(kSettingsChanged);
            changed.AddBool("remote", fRemote->Value() == B_CONTROL_ON);
            changed.AddString("address", fAddress->Text());
            changed.AddString("password", fPassword->Text());
            be_app->PostMessage(&changed);
            Quit();
            break;
        }
        default:
            BWindow::MessageReceived(message);
    }
}
