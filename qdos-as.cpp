/*
 * Copyright (c) 2023 Graeme Gregory <graeme@xora.org.uk>
 *
 * SPDX-License-Identifier: GPL-2.0
 */

#include "subprocess.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static void save_failed_source(const fs::path &generated, const fs::path &source)
{
    if (!fs::exists(generated))
        return;

    fs::path saved = source;
    saved += ".i";
    std::error_code error;
    fs::copy_file(generated, saved, fs::copy_options::overwrite_existing, error);
    if (error)
        std::cerr << "Could not save " << saved.string() << ": " << error.message() << '\n';
    else
        std::cout << "Faulty pre-processed source saved as: " << saved.string() << '\n';
}

static int assemble(const fs::path &source, const std::vector<std::string> &defines,
                    const std::vector<std::string> &assembler)
{
    std::ifstream original;
    if (!source.empty())
        original.open(source, std::ios::binary);
    std::string first_line;
    if (!std::getline(original, first_line) || first_line.find('#') == std::string::npos)
        return subprocess::run(assembler);

#ifdef _WIN32
    const auto process_id = _getpid();
#else
    const auto process_id = getpid();
#endif
    fs::path work = source;
    work += ".bak." + std::to_string(process_id);
    if (!fs::create_directory(work)) {
        std::cerr << "Backup directory already exists: " << work.string() << '\n';
        return 1;
    }

    const auto input = work / "input";
    const auto generated = work / "generated";
    const auto backup = work / "original";

    std::ofstream stripped(input, std::ios::binary);
    if (original.peek() != std::char_traits<char>::eof())
        stripped << original.rdbuf();
    stripped.close();
    const bool copied = stripped.good() && !original.bad();
    original.close();
    if (!copied) {
        std::cerr << "Could not prepare preprocessor input for " << source.string() << '\n';
        fs::remove(input);
        fs::remove(work);
        return 1;
    }

#ifdef _WIN32
    std::vector<std::string> cpp = {subprocess::tool_path("qdos-cpp"), "-P"};
#else
    std::vector<std::string> cpp = {"qdos-cpp", "-P"};
#endif
    if (source.has_parent_path()) {
        cpp.push_back("-I");
        cpp.push_back(source.parent_path().string());
    }
    cpp.insert(cpp.end(), defines.begin(), defines.end());
    cpp.insert(cpp.end(), {"-o", generated.string(), "-"});

#ifdef _WIN32
    std::FILE *stream = _wfopen(input.c_str(), L"rb");
#else
    std::FILE *stream = std::fopen(input.c_str(), "rb");
#endif
    if (!stream)
        std::perror("opening preprocessor input");
    std::unique_ptr<std::FILE, int (*)(std::FILE *)> cpp_input(stream, std::fclose);
    int result = cpp_input ? subprocess::run(cpp, cpp_input.get()) : 1;
    cpp_input.reset();
    if (result == 0) {
        fs::rename(source, backup);
        try {
            fs::rename(generated, source);
            result = subprocess::run(assembler);
            if (result != 0)
                save_failed_source(source, source);
        } catch (...) {
            fs::rename(backup, source);
            throw;
        }
        fs::rename(backup, source);
    } else {
        save_failed_source(generated, source);
    }

    fs::remove(input);
    fs::remove(generated);
    fs::remove(work);
    return result;
}

int main(int argc, char **argv)
{
    std::vector<std::string> assembler = {subprocess::tool_path("as68")};
    std::vector<std::string> defines;
    std::string source;
    std::string output;
    bool have_output = false;

    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "-o" || argument == "-D") {
            if (++index == argc) {
                std::cerr << argv[0] << ": " << argument << " requires an argument\n";
                return 1;
            }
            if (argument == "-o") {
                output = argv[index];
                have_output = true;
            } else {
                defines.push_back("-D" + std::string(argv[index]));
            }
        } else if (argument.compare(0, 2, "-D") == 0) {
            defines.push_back(argument);
        } else if (argument == "-gwass") {
            std::cerr << "GWass not yet supported\n";
        } else if (!argument.empty() && argument.front() == '-') {
            assembler.push_back(argument);
        } else if (!argument.empty()) {
            if (!source.empty()) {
                std::cerr << argv[0] << ": extraneous " << argument << " filename !\n";
                return 1;
            }
            source = argument;
        }
    }

    if (!source.empty())
        assembler.push_back(source);
    if (have_output)
        assembler.insert(assembler.end(), {"-o", output});

    try {
        return assemble(source, defines, assembler);
    } catch (const fs::filesystem_error &error) {
        std::cerr << argv[0] << ": " << error.what() << '\n';
        return 1;
    }
}
