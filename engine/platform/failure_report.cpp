#include "engine/platform/failure_report.hpp"

#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <filesystem>
#include <iterator>

#ifdef _WIN32
#include <windows.h>
#endif

namespace mm {
namespace {

std::string reportFile;
bool showsReport = false;

std::string currentFailure() {
    const std::exception_ptr active = std::current_exception();
    if (!active) return "Programm ohne Fehlermeldung abgebrochen";
    try {
        std::rethrow_exception(active);
    } catch (const std::exception& e) {
        return e.what();
    } catch (...) {
        return "Unbekannter Fehler";
    }
}

[[noreturn]] void reportAndQuit(int) {
    reportFailure(currentFailure());
    std::_Exit(3);
}

#ifdef _WIN32
std::string callersInProgram() {
    void* frames[32];
    const USHORT count = CaptureStackBackTrace(0, DWORD(std::size(frames)), frames, nullptr);
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    std::string list;
    for (USHORT i = 0; i < count; ++i) {
        char line[32];
        std::snprintf(line, sizeof line, " %llx", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(frames[i]) - base));
        list += line;
    }
    return list;
}

LONG WINAPI reportCrash(EXCEPTION_POINTERS* crash) {
    char head[96];
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const auto where = reinterpret_cast<uintptr_t>(crash->ExceptionRecord->ExceptionAddress);
    std::snprintf(head, sizeof head, "Absturz %08lx bei %llx, Aufrufer:", crash->ExceptionRecord->ExceptionCode,
                  static_cast<unsigned long long>(where - base));
    reportFailure(head + callersInProgram());
    return EXCEPTION_CONTINUE_SEARCH;
}
#endif

}  // namespace

void watchForFailures(const std::string& file, bool visible) {
    reportFile = file;
    showsReport = visible;
    std::signal(SIGABRT, reportAndQuit);
#ifdef _WIN32
    SetUnhandledExceptionFilter(reportCrash);
#endif
}

void reportFailure(const std::string& what) {
    std::fprintf(stderr, "Fehler: %s\n", what.c_str());
    if (!reportFile.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(reportFile).parent_path(), ec);
        if (std::FILE* f = std::fopen(reportFile.c_str(), "a")) {
            const std::time_t now = std::time(nullptr);
            char stamp[32];
            std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", std::localtime(&now));
            std::fprintf(f, "%s  %s\n", stamp, what.c_str());
            std::fclose(f);
        }
    }
#ifdef _WIN32
    if (showsReport) {
        const std::string text = "Das Spiel musste beendet werden.\n\n" + what + "\n\nProtokoll: " + reportFile;
        MessageBoxA(nullptr, text.c_str(), "MMAIRPG", MB_OK | MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
    }
#endif
}

}  // namespace mm
