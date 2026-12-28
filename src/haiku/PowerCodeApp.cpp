// Copyright 2026, the PowerCode contributors
// SPDX-License-Identifier: MIT
//
// PowerCode: a native window for OpenCode, the open-source coding agent.

#include <Alert.h>
#include <Application.h>
#include <Screen.h>

#include "Backend.h"
#include "MainWindow.h"
#include "Settings.h"

class PowerCodeApp : public BApplication {
public:
    PowerCodeApp()
        : BApplication("application/x-vnd.idumych-PowerCode"), fBackend(nullptr) {}

    virtual void ReadyToRun()
    {
        Settings settings;
        settings.Load();
        BRect screen = BScreen().Frame();
        BRect frame = settings.frame;
        // Keep it on a smaller screen than the one it was last on.
        frame.right = frame.left + std::min(frame.Width(), screen.Width() - 20);
        frame.bottom = frame.top + std::min(frame.Height(), screen.Height() - 40);
        if (!screen.Contains(frame.LeftTop()) || !screen.Contains(frame.RightBottom()))
            frame.OffsetTo(std::max(10.0f, (screen.Width() - frame.Width()) / 2),
                std::max(30.0f, (screen.Height() - frame.Height()) / 2));
        MainWindow* window = new MainWindow(frame, settings.folder);
        fBackend = new Backend(BMessenger(window), Settings::Directory() + "/server.log");
        fBackend->Run();
        window->SetBackend(BMessenger(fBackend));
        window->Show();
    }

    virtual bool QuitRequested()
    {
        if (fBackend != nullptr && fBackend->Lock()) {
            fBackend->Shutdown();
            fBackend->Quit();
            fBackend = nullptr;
        }
        return BApplication::QuitRequested();
    }

    virtual void AboutRequested()
    {
        BAlert* alert = new BAlert("About PowerCode",
            "PowerCode 0.1.0\n\n"
            "A native window for OpenCode, the open-source coding agent.\n"
            "It runs OpenCode's own server and shows its sessions.\n\n"
            "Not affiliated with or endorsed by the OpenCode project.\n\n"
            "© 2026 the PowerCode contributors. MIT licence.",
            "OK");
        alert->Go(nullptr);
    }

private:
    Backend* fBackend;
};

int main()
{
    PowerCodeApp app;
    app.Run();
    return 0;
}
