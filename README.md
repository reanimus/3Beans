# 3Beans
A low-level 3DS emulator.

### Overview
3Beans emulates the 3DS at a low level, which means that it runs the entire OS as if it were on real hardware. It can
boot the home menu and launch some games, but it's still young and has plenty of issues. It has both software and
hardware GPU rendering, but CPUs are still fully interpreted. My goal for this project is to achieve viable speeds with
full low-level emulation, and maybe explore some high-level elements down the road.

### Downloads
3Beans is available for Windows, macOS, and Linux. The latest builds are automatically provided via GitHub Actions,
and can be downloaded from the [releases page](https://github.com/Hydr8gon/3Beans/releases).

### Setup
To function, 3Beans requires files dumped from a physical 3DS with homebrew access. Old 3DS is preferable for the best
experience; new 3DS has more issues and is much slower. At minimum, you'll need `boot9.bin`, `boot11.bin`, and
`nand.bin`, all of which can be obtained using [GodMode9](https://github.com/d0k3/GodMode9). You might also want to
create `sd.img`, which can be any [FAT-formatted image file](https://kuribo64.net/get.php?id=mRJJ5GggXOPbKUMZ) to serve
as an SD card. These files can be configured in the path settings.

### Usage
Once the necessary files are present, 3Beans should function like the system they were dumped from. Controls can be
viewed and changed in the Settings menu. You can boot without a cartridge through the System menu, or select one through
the File menu. If you want to skip the home menu and load directly into a game, you can use the Cart Auto-Boot setting.
Note that 3Beans requires encrypted cartridge dumps, unlike high-level emulators which typically expect decrypted ones.
GodMode9 can dump both encrypted and decrypted ROMs, so make sure you get the right one.

### Contributing
This is a personal project, and I've decided to not review or accept pull requests for it. If you want to help, you can
test things and report issues or provide feedback. If you can afford it, you can also donate to motivate me and allow me
to spend more time on things like this. Nothing is mandatory, and I appreciate any interest in my projects, even if
you're just a user!

### Building
**Windows:** Install [MSYS2](https://www.msys2.org) and run the command
`pacman -Syu mingw-w64-ucrt-x86_64-{gcc,pkg-config,wxwidgets3.4-msw,portaudio,libepoxy,jbigkit,libpng,python} make` to get
dependencies. Navigate to the project root directory and run `make -j$(nproc)` to start building.

**macOS/Linux:** On the target system, install [wxWidgets](https://www.wxwidgets.org) (v3.3.2 or higher),
[PortAudio](https://www.portaudio.com), [Epoxy](https://github.com/anholt/libepoxy), and libpng. This can be done with a package
manager like [Homebrew](https://brew.sh) on macOS, or a built-in one on Linux. Run `make` in the project root directory
to start building.

### References
* [GBATEK](https://problemkaputt.de/gbatek.htm) - Incomplete but great reference for the 3DS hardware
* [3DBrew](https://www.3dbrew.org) - Comprehensive wiki covering high- and low-level details
* [libctru](https://github.com/devkitPro/libctru) - A homebrew library that shows how to interact with the OS
* [Teakra](https://github.com/wwylele/teakra) - The only source for newer aspects of the Teak architecture
* [Corgi3DS](https://github.com/PSI-Rockin/Corgi3DS) - The first LLE 3DS emulator, whose logs helped me debug

### Other Links
* [Hydra's Lair](https://hydr8gon.github.io) - Blog where I may or may not write about things
* [Discord Server](https://discord.gg/JbNz7y4) - A place to chat about my projects and stuff

### Lua scripting
Lua 5.4.7 is bundled and statically linked on every target; no Lua installation is required. Standard libraries and native module loading are available
(subject to platform linking conventions); scripts run with the application’s permissions.

Open **File → Scripting** to load Lua files or enter commands. Scripts can inspect memory,
control input and execution, capture screenshots, and debug individual ARM CPUs.
See [the scripting reference](docs/scripting.md) and [example scripts](scripts).

For automated tests, use headless mode with temporary boot paths:

```sh
3beans --headless --script test.lua --sd test-sd.img --nand nand.bin \
  --boot9 boot9.bin --boot11 boot11.bin --timeout 60
```

Scripts explicitly call `emu:start()` and `emu:runFrame()`. Returning exits headless mode;
uncaught errors and timeouts return a nonzero status. Boot-path overrides apply on the next
start/reset and never replace saved settings. The mounted images remain writable.

For homebrew bringup, `3beans --firm build/payload.firm --sd test-sd.img` loads the
host FIRM directly. Restart rereads the file after each rebuild; the SD image needs
no payload update. Lua provides `emu:loadFirm(path)` and a temporary `firm` path
override. Boot ROM dumps are still required. See [the handoff and compatibility
limits](docs/scripting.md#direct-homebrew-firm-loading).

`nix build` builds the application and runs the scripting tests. `make test` also runs the
synthetic firmware tests directly (requires Python 3). When using a Git checkout, add new
source files to Git before `nix build`, or use `nix build path:.` to include untracked files.

`make test-firmware` boots real firmware, which the tests above can't cover. It isn't part of
`make test` because you need to provide your own dumps:

    make test-firmware FIRMWARE_ARGS="--boot9 boot9.bin --boot11 boot11.bin --nand nand.bin \
        --sd sd.img --firm GodMode9.firm"

This boots the NAND to the HOME Menu and launches an application, and boots the FIRM until it
responds to buttons. Paths can also be set with variables such as `THREEBEANS_NAND`, and checks
without their files are skipped. The files are never modified. If the first HOME Menu slot isn't
an application, give the position of one with `--launch X,Y`. Add `--data-cache 1` to check the
faster ARM11 data cache setting as well. Screenshots are kept for each run;
run `python3 tests/test_firmware.py --help` for all options.

`make pgo` builds a faster `3beans` for your own use with profile-guided optimisation. It needs
clang, `llvm-profdata` from the same LLVM, and the same dumps as `make test-firmware`:

    make pgo FIRMWARE_ARGS="--boot9 boot9.bin --boot11 boot11.bin --nand nand.bin --sd sd.img"

This builds an instrumented copy, runs the firmware checks with it under both DSP backends and
ARM11 data cache settings, and builds again using what they executed. A HOME Menu frame took
about 8% less CPU time in testing. The Nix development shell provides `llvm-profdata`; with
Apple's clang, pass `LLVM_PROFDATA="xcrun llvm-profdata"`. A later `make` builds normally again
once a source file changes. The profile only helps what the checks ran and is specific to the
compiler, so it isn't meant for distributed builds.

With Nix, one command from a checkout does the same and leaves the result in `./result`:

    nix run .#pgo -- --boot9 boot9.bin --boot11 boot11.bin --nand nand.bin --sd sd.img

It runs `make pgo-profile` in the development shell and then builds the `3beans-pgo` package
with the profile. Only the profile is copied into the Nix store, never the dumps. To do the
second step by hand, set `THREEBEANS_PROFILE` to the absolute path of `build/pgo/3beans.profdata`
and run `nix build .#3beans-pgo --impure`. The default package is unaffected.
