// Copyright 2026, the PowerAgent contributors
// SPDX-License-Identifier: MIT

#include "Server.h"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace pc {

std::string FindInPath(const std::string& command)
{
    if (command.find('/') != std::string::npos)
        return access(command.c_str(), X_OK) == 0 ? command : "";
    const char* path = getenv("PATH");
    std::string dirs = path != nullptr ? path : "/bin:/usr/bin";
    size_t start = 0;
    while (start <= dirs.size()) {
        size_t end = dirs.find(':', start);
        if (end == std::string::npos)
            end = dirs.size();
        std::string candidate = dirs.substr(start, end - start) + "/" + command;
        if (end > start && access(candidate.c_str(), X_OK) == 0)
            return candidate;
        start = end + 1;
    }
    return "";
}

int FreePort()
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        return 0;
    struct sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t len = sizeof(addr);
    int port = 0;
    if (bind(fd, (struct sockaddr*)&addr, sizeof(addr)) == 0
        && getsockname(fd, (struct sockaddr*)&addr, &len) == 0)
        port = ntohs(addr.sin_port);
    close(fd);
    return port;
}

std::string RandomPassword()
{
    unsigned char bytes[24];
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0)
        return "";
    ssize_t n = read(fd, bytes, sizeof(bytes));
    close(fd);
    if (n != (ssize_t)sizeof(bytes))
        return "";
    std::string out;
    char hex[3];
    for (unsigned char b : bytes) {
        snprintf(hex, sizeof(hex), "%02x", b);
        out += hex;
    }
    return out;
}

bool ServerProcess::Start(const std::string& command, const std::string& logPath,
    std::string* error)
{
    Stop();
    std::string exe = FindInPath(command);
    if (exe.empty()) {
        *error = "Can't find the \"" + command + "\" command.";
        return false;
    }
    fPort = FreePort();
    fPassword = RandomPassword();
    if (fPort == 0 || fPassword.empty()) {
        *error = "Can't pick a port and password for the OpenCode server.";
        return false;
    }

    // Everything the child needs is prepared here: after fork() it only execs.
    std::string port = std::to_string(fPort);
    std::vector<std::string> args = {exe, "serve", "--hostname", "127.0.0.1", "--port", port};
    std::vector<char*> argv;
    for (std::string& a : args)
        argv.push_back(&a[0]);
    argv.push_back(nullptr);
    std::vector<std::string> env;
    for (char** e = environ; *e != nullptr; e++) {
        if (strncmp(*e, "OPENCODE_SERVER_PASSWORD=", 25) != 0)
            env.push_back(*e);
    }
    env.push_back("OPENCODE_SERVER_PASSWORD=" + fPassword);
    std::vector<char*> envp;
    for (std::string& e : env)
        envp.push_back(&e[0]);
    envp.push_back(nullptr);
    int log = open(logPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (log < 0) {
        *error = "Can't write the server log " + logPath + ": " + strerror(errno);
        return false;
    }
    int devnull = open("/dev/null", O_RDONLY);

    pid_t pid = fork();
    if (pid < 0) {
        *error = std::string("Can't start the OpenCode server: ") + strerror(errno);
        close(log);
        close(devnull);
        return false;
    }
    if (pid == 0) {
        setpgid(0, 0);
        dup2(devnull, 0);
        dup2(log, 1);
        dup2(log, 2);
        execve(argv[0], argv.data(), envp.data());
        _exit(127);
    }
    setpgid(pid, pid);
    close(log);
    close(devnull);
    fPid = pid;
    return true;
}

bool ServerProcess::Running()
{
    if (fPid <= 0)
        return false;
    int status;
    if (waitpid(fPid, &status, WNOHANG) == fPid) {
        fPid = -1;
        return false;
    }
    return true;
}

void ServerProcess::Stop()
{
    if (fPid <= 0)
        return;
    kill(-fPid, SIGTERM);
    for (int i = 0; i < 30; i++) {
        if (waitpid(fPid, nullptr, WNOHANG) == fPid) {
            fPid = -1;
            return;
        }
        usleep(100000);
    }
    kill(-fPid, SIGKILL);
    waitpid(fPid, nullptr, 0);
    fPid = -1;
}

}  // namespace pc
