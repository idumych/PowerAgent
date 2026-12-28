// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT

#include "Settings.h"

#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <Message.h>
#include <Path.h>

std::string Settings::Directory()
{
    BPath path;
    if (find_directory(B_USER_SETTINGS_DIRECTORY, &path, true) != B_OK)
        path.SetTo("/tmp");
    path.Append("PowerAgent");
    create_directory(path.Path(), 0700);
    return path.Path();
}

void Settings::Load()
{
    BPath home;
    if (find_directory(B_USER_DIRECTORY, &home) == B_OK)
        folder = home.Path();
    BFile file((Directory() + "/settings").c_str(), B_READ_ONLY);
    BMessage m;
    if (file.InitCheck() != B_OK || m.Unflatten(&file) != B_OK)
        return;
    BRect r;
    if (m.FindRect("frame", &r) == B_OK && r.IsValid())
        frame = r;
    const char* f;
    if (m.FindString("folder", &f) == B_OK && BEntry(f).IsDirectory())
        folder = f;
    remote = m.GetBool("remote", false);
    if (m.FindString("address", &f) == B_OK && *f != 0)
        address = f;
    if (m.FindString("password", &f) == B_OK)
        password = f;
}

void Settings::Save() const
{
    BMessage m;
    m.AddRect("frame", frame);
    m.AddString("folder", folder.c_str());
    m.AddBool("remote", remote);
    m.AddString("address", address.c_str());
    m.AddString("password", password.c_str());
    // It may hold a server password: only for this user.
    BFile file((Directory() + "/settings").c_str(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
    if (file.InitCheck() == B_OK) {
        file.SetPermissions(0600);
        m.Flatten(&file);
    }
}
