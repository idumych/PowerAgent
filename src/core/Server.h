// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT
//
// Runs OpenCode's server (`opencode serve`) for PowerAgent: on a free local
// port, with a fresh password, in its own process group so that quitting
// stops it and every program it started.

#ifndef POWERAGENT_SERVER_H
#define POWERAGENT_SERVER_H

#include <string>
#include <sys/types.h>

namespace pc {

std::string FindInPath(const std::string& command);
int FreePort();
std::string RandomPassword();

class ServerProcess {
public:
    ~ServerProcess() { Stop(); }

    // Starts `command serve` with its output in logPath. False with *error set
    // if it couldn't be started.
    bool Start(const std::string& command, const std::string& logPath, std::string* error);
    bool Running();
    void Stop();

    int Port() const { return fPort; }
    const std::string& Password() const { return fPassword; }

private:
    pid_t fPid = -1;
    int fPort = 0;
    std::string fPassword;
};

}  // namespace pc

#endif  // POWERAGENT_SERVER_H
