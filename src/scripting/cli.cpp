#include "cli.h"
#include "build_info.h"
#include <cstdlib>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <cctype>
#include <stdexcept>

LaunchOptions launchOptions;
const char* commandVersion() {
    return "3Beans\n"
           "revision: " B3_BUILD_REVISION "\n"
           "state: " B3_BUILD_DIRTY "\n"
           "date: " B3_BUILD_DATE "\n"
           "date-kind: " B3_BUILD_DATE_KIND "\n";
}
const char* commandHelp() {
    return "Usage: 3beans [--headless] [--script file.lua] [--firm homebrew.firm] [--sd image] [--nand image]\n"
           "              [--boot9 file] [--boot11 file] [--timeout seconds] [--config-dir directory]\n"
           "              [--skip-unhandled-instructions ARM9,ARM11] [--trap-unhandled-instructions ARM9,ARM11]\n"
           "              [--copy-on-write] [--trap-unknown-registers] [--system-type 0|1|2] [--unit-type 0|1|2|3]\n"
           "              [--data-cache 0|1]\n"
           "--version prints build identity and exits; --help prints this help.\n"
           "--trap-unknown-registers stops on unknown MMIO, CP15 and I2C register accesses.\n"
           "--copy-on-write keeps SD, NAND and MCU RAM writes in memory for this session.\n"
           "Scripts run in order. Headless scripts explicitly start and advance emulation.\n"
           "--firm selects direct homebrew boot; desktop starts it automatically without scripts.\n"
           "Unhandled instructions trap by default. --skip-unhandled-instructions logs and skips selected CPU types.\n"
           "--trap-unhandled-instructions re-enables traps; last option per CPU type wins (all cores). UDF always traps.\n"
           "--system-type: 0=automatic, 1=Old 3DS, 2=New 3DS; --unit-type: 0=retail, 1/2/3=development.\n"
           "--data-cache: 0=model the ARM11 data caches throughout, 1=only until the ARM11 leaves its boot ROM (faster).\n"
           "Boot paths and hardware model override saved settings for this process only, on start/reset.\n";
}
void LaunchOptions::parse(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--trap-unknown-registers") {
            trapUnknownRegisters = true;
            continue;
        }
        if (arg == "--copy-on-write") {
            copyOnWrite = true;
            continue;
        }
        if (arg == "--version") {
            version = true;
            continue;
        }
        if (arg == "--headless") {
            headless = true;
            continue;
        }
        if (arg == "--help" || arg == "-h") {
            help = true;
            continue;
        }
        if (arg != "--script" && arg != "--sd" && arg != "--nand" && arg != "--boot9" && arg != "--boot11" &&
            arg != "--system-type" && arg != "--unit-type" && arg != "--data-cache" &&
            arg != "--skip-unhandled-instructions" && arg != "--trap-unhandled-instructions" && arg != "--firm" && arg != "--timeout" && arg != "--config-dir")
            throw std::runtime_error("Unknown option: " + arg);
        if (++i == argc)
            throw std::runtime_error("Missing value for " + arg);
        std::string value = argv[i];
        if (arg == "--system-type" || arg == "--unit-type" || arg == "--data-cache") {
            char maximum = arg == "--system-type" ? '2' : arg == "--unit-type" ? '3' : '1';
            if (value.size() != 1 || value[0] < '0' || value[0] > maximum)
                throw std::runtime_error(arg + " requires an integer from 0 to " + maximum);
            (arg == "--system-type" ? systemType : arg == "--unit-type" ? unitType : dataCacheModel) = value[0] - '0';
        }
        else if (arg == "--trap-unhandled-instructions" || arg == "--skip-unhandled-instructions") {
            size_t start = 0;
            do {
                size_t end = value.find(',', start);
                std::string cpu = value.substr(start, end == std::string::npos ? end : end - start);
                size_t first = cpu.find_first_not_of(" \t\r\n");
                if (first == std::string::npos)
                    throw std::runtime_error("Empty CPU type in " + arg + "; expected ARM9 or ARM11");
                cpu = cpu.substr(first, cpu.find_last_not_of(" \t\r\n") - first + 1);
                std::transform(cpu.begin(), cpu.end(), cpu.begin(), [](unsigned char c) { return std::toupper(c); });
                unsigned mask;
                if (cpu == "ARM9") mask = TrapArm9;
                else if (cpu == "ARM11") mask = TrapArm11;
                else throw std::runtime_error("Unknown CPU type in " + arg + ": " + cpu + "; expected ARM9 or ARM11");
                if (arg == "--skip-unhandled-instructions") trapUnhandled &= ~mask;
                else trapUnhandled |= mask;
                if (end == std::string::npos) break;
                start = end + 1;
            } while (true);
        }
        else if (arg == "--script")
            scripts.push_back(ScriptSession::absolutePath(value));
        else if (arg == "--config-dir")
            configDir = ScriptSession::absolutePath(value);
        else if (arg == "--timeout") {
            size_t used = 0;
            timeout = std::stod(value, &used);
            if (used != value.size() || !std::isfinite(timeout) || timeout <= 0 || timeout > 86400)
                throw std::runtime_error("Timeout must be greater than zero and at most 86400 seconds");
        } else
            paths[arg.substr(2)] = ScriptSession::absolutePath(value);
    }
    if (headless && scripts.empty() && !help && !version)
        throw std::runtime_error("--headless requires at least one --script");
}
void LaunchOptions::apply(ScriptSession& session) const {
    session.trapUnknownRegisters = trapUnknownRegisters;
    session.copyOnWrite = copyOnWrite;
    session.trapUnhandled = trapUnhandled;
    session.systemType = systemType;
    session.unitType = unitType;
    session.dataCacheModel = dataCacheModel;
    for (auto& p : paths)
        session.setPath(p.first, p.second);
    if (headless)
        session.setTimeout(timeout);
}
std::string defaultConfigDir() {
    if (FILE* f = fopen("3beans.ini", "r")) {
        fclose(f);
        return ".";
    }
    auto env = [](const char* key) {
        const char* value = getenv(key);
        return value ? std::string(value) : std::string();
    };
#ifdef WINDOWS
    return env("APPDATA") + "/3Beans";
#elif defined(MACOS)
    return env("HOME") + "/Library/Application Support/3Beans";
#else
    std::string base = env("XDG_CONFIG_HOME");
    if (base.empty())
        base = env("HOME") + "/.config";
    return base + "/3beans";
#endif
}
int runHeadless(const LaunchOptions& options) {
    try {
        std::string configDir = ScriptSession::absolutePath(options.configDir.empty() ? defaultConfigDir() : options.configDir);
        fprintf(stderr, "Configuration directory: %s\n", configDir.c_str());
        bool loaded = Settings::load(configDir, false);
        if (!loaded) fprintf(stderr, "Configuration file unavailable; using defaults\n");
        ScriptSession session(true);
        session.errorOutput = [](const std::string& text) { fprintf(stderr, "%s\n", text.c_str()); };
        options.apply(session);
        for (auto& script : options.scripts)
            if (!session.runFile(script))
                return session.failureCode();
        session.stop();
        return session.failureCode();
    } catch (const ScriptHostError& e) {
        fprintf(stderr, "%s\n", e.what());
        return e.kind;
    } catch (const std::exception& e) {
        fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
