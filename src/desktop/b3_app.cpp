/*
    Copyright 2023-2026 Hydr8gon

    This file is part of 3Beans.

    3Beans is free software: you can redistribute it and/or modify it
    under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    3Beans is distributed in the hope that it will be useful, but
    WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
    General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with 3Beans. If not, see <https://www.gnu.org/licenses/>.
*/

#include <wx/filename.h>
#include <wx/stdpaths.h>
#include "b3_app.h"
#include "../scripting/cli.h"

int b3App::audBufSize = 1024;
int b3App::keyBinds[] = {
    'L', 'K', 'G', 'H', WXK_RIGHT, WXK_LEFT, WXK_UP, WXK_DOWN, // A, B, Select, Start, D-pad
    'P', 'Q', 'O', 'I', 'D', 'A', 'W', 'S', WXK_SHIFT, WXK_SPACE // R, L, X, Y, L-stick, Home
};

bool b3App::OnInit() {
    // Define and add platform-specific settings
    std::vector<Setting> platSettings = {
        Setting("audBufSize", &audBufSize, false),
        Setting("keyA", &keyBinds[0], false),
        Setting("keyB", &keyBinds[1], false),
        Setting("keySelect", &keyBinds[2], false),
        Setting("keyStart", &keyBinds[3], false),
        Setting("keyRight", &keyBinds[4], false),
        Setting("keyLeft", &keyBinds[5], false),
        Setting("keyUp", &keyBinds[6], false),
        Setting("keyDown", &keyBinds[7], false),
        Setting("keyR", &keyBinds[8], false),
        Setting("keyL", &keyBinds[9], false),
        Setting("keyX", &keyBinds[10], false),
        Setting("keyY", &keyBinds[11], false),
        Setting("keyLRight", &keyBinds[12], false),
        Setting("keyLLeft", &keyBinds[13], false),
        Setting("keyLUp", &keyBinds[14], false),
        Setting("keyLDown", &keyBinds[15], false),
        Setting("keyLMod", &keyBinds[16], false),
        Setting("keyHome", &keyBinds[17], false)
    };
    Settings::add(platSettings);

    SetAppName("3Beans");
    Settings::load(launchOptions.configDir.empty() ? defaultConfigDir() : launchOptions.configDir);

    // Initialize audio and the frame
    audioInitialized = Pa_Initialize() == paNoError;
    frame = new b3Frame();
    return true;
}

int b3App::OnExit() {
    // Clean up audio before exiting
    if (audioInitialized) Pa_Terminate();
    return wxApp::OnExit();
}
