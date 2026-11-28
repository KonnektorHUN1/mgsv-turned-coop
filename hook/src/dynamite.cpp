#include "dynamite.h"
#include "windows.h"
#include <eh.h>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>

#include "Config.h"
#include "Messagebox.h"
#include "MinHook.h"
#include "Tpp/TppGameObject.h"
#include "Tpp/TppNPCLifeState.h"
#include "memtag.h"
#include "mgsvtpp_addresses_1_0_15_3_en.h"
#include "mgsvtpp_addresses_24176213_en.h"
#include "mgsvtpp_func_typedefs.h"
#include "patch.h"
#include "spdlog/sinks/basic_file_sink.h"
#include "spdlog/spdlog.h"
#include "util.h"

#include "DynamiteHook.h"
#include "DynamiteLua.h"

namespace Dynamite {
    void Dynamite::AbortHandler(int signal_number) {
        auto l = spdlog::get(logName);
        if (l != nullptr) {
            l->error("abort was called");
            l->flush();
        }
    }

    void TerminateHandler() {
        const auto l = spdlog::get(logName);
        if (l != nullptr) {
            l->error("terminate was called");
            l->flush();
        }

        terminate_Original();
    }

    LONG WINAPI Dynamite::UnhandledExceptionHandler(EXCEPTION_POINTERS * /*ExceptionInfo*/) {
        const auto log = spdlog::get(logName);
        if (log != nullptr) {
            log->error("Unhandled exception");
            log->flush();
        }

        // return g_showCrashDialog ? EXCEPTION_CONTINUE_SEARCH : EXCEPTION_EXECUTE_HANDLER;
        return EXCEPTION_CONTINUE_SEARCH;
    }

    void Dynamite::ReadConfig() {
        ConfigValidateResult r{};
        if (!cfg.Read(&r)) {
            spdlog::error(r.Message);
            ShowMessageBox(r.Message.c_str(), "Config error", MB_ICONERROR);
            exit(1);
        }

        cfg.Log();
    }

    void Dynamite::RebaseAddresses() {
        for (const auto &[name, addr] : addressSet) {
            if (addr == 0) {
                continue; // unknown for this game version: keep it 0 so it fails loudly instead of pointing anywhere
            }
            const uint64_t rebasedAddr = (addr - BaseAddr) + RealBaseAddr;
            addressSet[name] = rebasedAddr;
        }
    }

    void Dynamite::SetupLogger() {
        log = spdlog::basic_logger_st(logName, logPath.string(), true);
        spdlog::set_default_logger(log);
        // using `flush_every` with multithreaded logger will result in application hang during DLL_PROCESS_DETACH
        spdlog::flush_on(spdlog::level::info);
        log->info("starting");
        log->info("dynamite {}", SOFTWARE_VERSION);
    }

    Dynamite::Dynamite() : thisModule{GetModuleHandle(nullptr)} {
        signal(SIGABRT, &AbortHandler);
        terminate_Original = std::set_terminate(TerminateHandler);
        _set_abort_behavior(1, _WRITE_ABORT_MSG);
        SetUnhandledExceptionFilter(UnhandledExceptionHandler);

        // Config, logs and mod data use paths relative to the game folder. Make sure the working directory is the
        // folder of the running exe, even when a launcher started the game from somewhere else.
        {
            WCHAR exePathBuf[MAX_PATH]{0};
            GetModuleFileNameW(GetModuleHandle(nullptr), exePathBuf, MAX_PATH);
            SetCurrentDirectoryW(std::filesystem::path(exePathBuf).parent_path().c_str());
        }

        SetupLogger();

        // mgo bad
        HMODULE hExe = GetModuleHandle(nullptr);
        WCHAR fullPath[MAX_PATH]{0};
        GetModuleFileNameW(hExe, fullPath, MAX_PATH);
        std::filesystem::path path(fullPath);
        std::wstring exeName = path.filename().c_str();
        if (exeName.find(L"mgo") != std::wstring::npos) {
            return;
        }

        gameVersion = DetectGameVersion(hExe);
        log->info("game version: {} (PE timestamp {})", GameVersionName(gameVersion), ReadPeTimeStamp(hExe));
        switch (gameVersion) {
        case GameVersion::V1_0_15_3:
            addressSet = mgsvtpp_adresses_1_0_15_3_en;
            break;
        case GameVersion::Steam24176213:
            addressSet = mgsvtpp_adresses_24176213_en;
            break;
        default: {
            // Unknown exe: hooking fixed addresses would crash or corrupt the game. Leave it untouched.
            auto msg = "Dynamite does not support this version of mgsvtpp.exe, co-op is disabled. "
                       "The game will start without the mod.";
            log->error(msg);
            ShowMessageBox(msg, "Dynamite", MB_ICONWARNING);
            return;
        }
        }

        MH_Initialize();

        RealBaseAddr = (size_t)GetModuleHandle(nullptr);

        RebaseAddresses();
        SetFuncPtrs();
        ReadConfig();
        CreateHooks();
        dynamiteCore.WithConfig(&cfg);
    }

    Dynamite::~Dynamite() {
        MH_Uninitialize();
    }


}