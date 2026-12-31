#pragma once
#include <map>
#include <string>
#include <vector>
#include "session.h"

struct LaunchOptions {
    bool headless = false, help = false, version = false;
    double timeout = 0;
    // -1 inherits saved settings; zero is an explicit override.
    int systemType = -1, unitType = -1, dataCacheModel = -1;
    bool copyOnWrite = false;
    bool trapUnknownRegisters = false;
    unsigned trapUnhandled = TrapArm9 | TrapArm11;
    std::string configDir;
    std::vector<std::string> scripts;
    std::map<std::string, std::string> paths;
    void parse(int argc, char** argv);
    void apply(ScriptSession& session) const;
};
extern LaunchOptions launchOptions;
std::string defaultConfigDir();
int runHeadless(const LaunchOptions& options);
const char* commandHelp();

const char* commandVersion();
