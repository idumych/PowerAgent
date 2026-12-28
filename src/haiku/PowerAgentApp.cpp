// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT
//
// PowerAgent: a native window for OpenCode, the open-source coding agent.

#include <Alert.h>
#include <Application.h>
#include <Screen.h>

#include "Backend.h"
#include "MainWindow.h"
#include "Messages.h"
#include "Settings.h"
#include "SettingsWindow.h"

class PowerAgentApp : public BApplication {
public:
    PowerAgentApp()
        : BApplication("application/x-vnd.idumych-PowerAgent"), fBackend(nullptr) {}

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
        fWindow = new MainWindow(frame, settings.folder);
        _StartBackend(settings);
        fWindow->Show();
    }

    virtual void MessageReceived(BMessage* message)
    {
        switch (message->what) {
            case kOpenSettings: {
                Settings settings;
                settings.Load();
                (new SettingsWindow(fWindow, settings.remote, settings.address.c_str(),
                    settings.password.c_str()))->Show();
                break;
            }
            case kSettingsChanged: {
                Settings settings;
                settings.Load();
                settings.remote = message->GetBool("remote", false);
                settings.address = message->GetString("address", "");
                settings.password = message->GetString("password", "");
                settings.Save();
                _StopBackend();
                _StartBackend(settings);
                break;
            }
            default:
                BApplication::MessageReceived(message);
        }
    }

    virtual bool QuitRequested()
    {
        _StopBackend();
        return BApplication::QuitRequested();
    }

    virtual void AboutRequested()
    {
        BAlert* alert = new BAlert("About PowerAgent",
            "PowerAgent 0.1.0\n\n"
            "A native window for OpenCode, the open-source coding agent.\n"
            "It runs OpenCode's own server and shows its sessions.\n\n"
            "Not affiliated with or endorsed by the OpenCode project.\n\n"
            "© 2026 the PowerAgent contributors. MIT licence.",
            "OK");
        alert->Go(nullptr);
    }

private:
    void _StartBackend(const Settings& settings)
    {
        fBackend = new Backend(BMessenger(fWindow), Settings::Directory() + "/server.log",
            settings.remote, settings.address, settings.password);
        // The window must know its new backend before the backend's first message.
        BMessage m(kSetBackend);
        m.AddMessenger("backend", BMessenger(fBackend));
        fWindow->PostMessage(&m);
        fBackend->Run();
    }

    void _StopBackend()
    {
        if (fBackend != nullptr && fBackend->Lock()) {
            fBackend->Shutdown();
            fBackend->Quit();
        }
        fBackend = nullptr;
    }

    MainWindow* fWindow = nullptr;
    Backend* fBackend;
};

int main()
{
    PowerAgentApp app;
    app.Run();
    return 0;
}
