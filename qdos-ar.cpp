/*
 * Copyright (c) 2023 Graeme Gregory <graeme@xora.org.uk>
 *
 * SPDX-License-Identifier: GPL-2.0
 */

#include "subprocess.h"

#include <memory>

#ifdef _WIN32
#include <fcntl.h>
#include <windows.h>
#endif

static std::FILE *open_member_list()
{
#ifdef _WIN32
    wchar_t directory[MAX_PATH];
    wchar_t filename[MAX_PATH];
    const auto size = GetTempPathW(MAX_PATH, directory);
    if (size == 0 || size >= MAX_PATH || !GetTempFileNameW(directory, L"qds", 0, filename)) {
        errno = EIO;
        return nullptr;
    }

    const int fd = _wopen(filename, _O_RDWR | _O_BINARY | _O_TEMPORARY);
    if (fd < 0) {
        const int error = errno;
        DeleteFileW(filename);
        errno = error;
        return nullptr;
    }

    std::FILE *file = _fdopen(fd, "w+b");
    if (!file) {
        const int error = errno;
        _close(fd);
        errno = error;
    }
    return file;
#else
    return std::tmpfile();
#endif
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        std::cerr << "Error invalid arguments!\n";
        return 1;
    }

    std::string flags = argv[1];
    if (flags.empty() || flags.front() != '-')
        flags.insert(0, "-");

    const char *const slb = QDOS_BINDIR "/slb" QDOS_EXEEXT;
    if (flags == "-rc" || flags == "-rcv" || flags == "-r" || flags == "-c") {
        std::vector<std::string> arguments = {slb, flags, "-ek", argv[2]};
        arguments.insert(arguments.end(), argv + 3, argv + argc);
        subprocess::run(arguments);
    } else if (flags == "-x" || flags == "-xv") {
        // A temporary stream gives slb the member list followed by EOF.
        std::unique_ptr<std::FILE, int (*)(std::FILE *)> members(open_member_list(), std::fclose);
        if (!members) {
            std::perror("creating extraction member list");
            return 1;
        }

        for (int i = 3; i < argc; ++i) {
            if (std::fprintf(members.get(), "%s\n", argv[i]) < 0) {
                std::perror("writing extraction member list");
                return 1;
            }
        }
        if (std::fseek(members.get(), 0, SEEK_SET) != 0) {
            std::perror("rewinding extraction member list");
            return 1;
        }
        subprocess::run({slb, flags, "-m-", argv[2]}, members.get());
    } else {
        std::cout << "Sorry, only -rc or -x \n";
        return 127;
    }

    // qdos-ar.sh exits successfully after any supported operation.
    return 0;
}
