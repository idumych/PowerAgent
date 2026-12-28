// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT
//
// Messages between the window and the backend looper.

#ifndef POWERAGENT_MESSAGES_H
#define POWERAGENT_MESSAGES_H

#include <SupportDefs.h>

enum {
    // window -> backend
    kLoadSessions = 'lses',     // (nothing)
    kLoadMessages = 'lmsg',     // "session"
    kSendPrompt = 'prmt',       // "session" (empty: create one in "folder"), "text", "folder"
    kInterrupt = 'intr',        // "session"
    kReplyPermission = 'rply',  // "session", "request", "decision": once/always/reject
    kDeleteSession = 'dses',    // "session"

    // backend -> window
    kServerStatus = 'srvs',     // "text", "ready" (bool), "failed" (bool); when first
                                // ready also "remote" (bool) and the server's "folder"
    kSessionsLoaded = 'sesl',   // "id", "title", "folder" (one each per session, newest first)
    kMessagesLoaded = 'msgl',   // "session", "kind" (int32), "text", "detail", "message", "tool"
    kSessionCreated = 'sesc',   // "session"
    kServerEvent = 'sevt',      // "data": one event's JSON
    kRequestFailed = 'rfai',    // "text"
    kPermissionsLoaded = 'perl', // "session", "request", "action", "resources" (one each)

    // settings
    kOpenSettings = 'oset',     // to the application
    kSettingsChanged = 'schg',  // to the application: "remote", "address", "password"
    kSetBackend = 'sbck',       // to the window: "backend" (BMessenger)

    // window internal
    kNewSession = 'nses',
    kOpenFolder = 'ofld',
    kFolderChosen = 'fchs',
    kSessionSelected = 'ssel',
    kSend = 'send',
    kStop = 'stop',
    kPermissionAnswer = 'pans',
};

#endif  // POWERAGENT_MESSAGES_H
