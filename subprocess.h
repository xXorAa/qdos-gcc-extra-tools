/*
 * Copyright (c) 2023 Graeme Gregory <graeme@xora.org.uk>
 *
 * SPDX-License-Identifier: GPL-2.0
 */

#ifndef QDOS_SUBPROCESS_H
#define QDOS_SUBPROCESS_H

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <io.h>
#include <process.h>
#include <windows.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace subprocess {

inline std::string tool_path(const char *name)
{
#ifdef _WIN32
    char executable[MAX_PATH];
    const auto length = GetModuleFileNameA(nullptr, executable, MAX_PATH);
    if (length && length < MAX_PATH) {
        std::string path(executable, length);
        const auto slash = path.find_last_of("/\\");
        if (slash != std::string::npos)
            return path.substr(0, slash + 1) + name + QDOS_EXEEXT;
    }
#endif
    return std::string(QDOS_BINDIR "/") + name + QDOS_EXEEXT;
}

#ifdef _WIN32
// The Windows spawn functions join argv into a command line for the child.
inline std::string quote_argument(const std::string &argument)
{
    std::string quoted = "\"";
    std::size_t backslashes = 0;
    for (char character : argument) {
        if (character == '\\') {
            ++backslashes;
            continue;
        }
        quoted.append(backslashes * (character == '"' ? 2 : 1), '\\');
        backslashes = 0;
        if (character == '"')
            quoted += '\\';
        quoted += character;
    }
    quoted.append(backslashes * 2, '\\');
    return quoted + '"';
}
#endif

inline int run(const std::vector<std::string> &arguments, std::FILE *input = nullptr)
{
#ifdef _WIN32
    std::vector<std::string> quoted;
    for (const auto &argument : arguments)
        quoted.push_back(quote_argument(argument));
    std::vector<const char *> argv;
    for (const auto &argument : quoted)
        argv.push_back(argument.c_str());
    argv.push_back(nullptr);

    int saved_stdin = -1;
    if (input) {
        saved_stdin = _dup(0);
        if (saved_stdin < 0 || _dup2(_fileno(input), 0) < 0) {
            std::perror("redirecting subprocess input");
            if (saved_stdin >= 0)
                _close(saved_stdin);
            return 1;
        }
    }

    const auto status = _spawnvp(_P_WAIT, arguments.front().c_str(), argv.data());
    const int spawn_error = errno;
    if (saved_stdin >= 0) {
        _dup2(saved_stdin, 0);
        _close(saved_stdin);
    }
    if (status == -1) {
        std::cerr << arguments.front() << ": " << std::strerror(spawn_error) << '\n';
        return 127;
    }
    return static_cast<int>(status);
#else
    std::vector<char *> argv;
    for (const auto &argument : arguments)
        argv.push_back(const_cast<char *>(argument.c_str()));
    argv.push_back(nullptr);

    const pid_t child = fork();
    if (child < 0) {
        std::perror("fork");
        return 1;
    }
    if (child == 0) {
        if (input && dup2(fileno(input), STDIN_FILENO) < 0) {
            std::perror("redirecting subprocess input");
            _exit(1);
        }
        execvp(argv.front(), argv.data());
        const int exec_error = errno;
        std::perror(argv.front());
        _exit(exec_error == ENOENT ? 127 : 126);
    }

    int status;
    while (waitpid(child, &status, 0) < 0) {
        if (errno == EINTR)
            continue;
        std::perror("waitpid");
        return 1;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
#endif
}

} // namespace subprocess

#endif
