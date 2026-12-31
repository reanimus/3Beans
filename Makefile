NAME := 3beans
BUILD := build
META := meta
SRCS := src src/core src/core/arm src/core/convert src/core/dsp src/core/gpu src/core/io src/core/memory src/desktop src/scripting
LUA_DIR := third_party/lua
LUA_LIB := $(BUILD)/$(LUA_DIR)/liblua.a
LUA_CFLAGS := -O2 -std=c++11 -x c++ -include third_party/lua_cpp.h
ARGS := -g -O3 -flto -std=c++11 -DLOG_LEVEL=0 $(PGO_ARGS)
LIBS := $(shell pkg-config --libs portaudio-2.0 epoxy libpng)
INCS := -I$(BUILD) -I$(LUA_DIR) $(shell pkg-config --cflags portaudio-2.0 epoxy libpng)

# Flatpak's directory source may omit .git. Its outer make invocation writes
# this metadata before copying the source. Explicit make/environment values win.
BUILD_GIT_ROOT := $(shell git rev-parse --show-toplevel 2>/dev/null)
ifneq ($(BUILD_GIT_ROOT),$(CURDIR))
-include meta/build-identity.mk
BUILD_REVISION ?= unknown
BUILD_DIRTY ?= unknown
endif
BUILD_REVISION ?= $(shell git rev-parse --verify HEAD 2>/dev/null || echo unknown)
BUILD_DIRTY ?= $(shell if git rev-parse --verify HEAD >/dev/null 2>&1; then if test -n "$$(git status --porcelain --untracked-files=no)"; then echo dirty; else echo clean; fi; else echo unknown; fi)
BUILD_DATE ?= $(shell if test -n "$$SOURCE_DATE_EPOCH"; then date -u -d "@$$SOURCE_DATE_EPOCH" +%Y-%m-%dT%H:%M:%SZ 2>/dev/null || date -u -r "$$SOURCE_DATE_EPOCH" +%Y-%m-%dT%H:%M:%SZ; else date -u +%Y-%m-%dT%H:%M:%SZ; fi)
BUILD_DATE_KIND ?= $(if $(SOURCE_DATE_EPOCH),source-epoch,build-time)
export BUILD_REVISION BUILD_DIRTY BUILD_DATE BUILD_DATE_KIND

APPNAME := 3Beans
PKGNAME := com.hydra.threebeans
DESTDIR ?= /usr
CXX ?= g++

ifeq ($(OS),Windows_NT)
  ARGS += -static -DWINDOWS
  LIBS += $(shell pkg-config --static --libs libpng)
  LIBS += $(shell wx-config-static --libs --gl-libs) -lole32 -lsetupapi -lwinmm
  INCS += $(shell wx-config-static --cxxflags)
else
  LIBS += $(shell wx-config --libs --gl-libs)
  INCS += $(shell wx-config --cxxflags)
  ifeq ($(shell uname -s),Darwin)
    LUA_CFLAGS += -DLUA_USE_MACOSX
    ARGS += -DMACOS
    LIBS += -headerpad_max_install_names
  else
    ARGS += -no-pie
    LUA_CFLAGS += -DLUA_USE_LINUX
    LIBS += -lGL -ldl -lm -Wl,--dynamic-list=third_party/lua.exports
  endif
endif

CPPFILES := $(foreach dir,$(SRCS),$(wildcard $(dir)/*.cpp))
HFILES := $(foreach dir,$(SRCS),$(wildcard $(dir)/*.h))
OFILES := $(patsubst %.cpp,$(BUILD)/%.o,$(CPPFILES))

ifeq ($(OS),Windows_NT)
  OFILES += $(BUILD)/icon-windows.o
  # MinGW LTO can discard inline wxWidgets virtual thunks referenced by its
  # static libraries. Compile the desktop normally; keep LTO for the core.
  $(BUILD)/src/desktop/%.o: ARGS := $(filter-out -flto%,$(ARGS))
endif

all: $(NAME)

ifneq ($(OS),Windows_NT)
ifeq ($(uname -s),Darwin)

install: $(NAME)
	$(META)/mac-bundle.sh
	cp -r $(APPNAME).app /Applications/

uninstall:
	rm -rf /Applications/$(APPNAME).app

else

flatpak: $(BUILD)/build_info.h
	@printf 'BUILD_REVISION ?= %s\nBUILD_DIRTY ?= %s\nBUILD_DATE ?= %s\nBUILD_DATE_KIND ?= %s\n' "$$BUILD_REVISION" "$$BUILD_DIRTY" "$$BUILD_DATE" "$$BUILD_DATE_KIND" > meta/build-identity.mk
	flatpak-builder --repo=repo --force-clean build-flatpak $(META)/$(PKGNAME).yml
	flatpak build-bundle repo $(NAME).flatpak $(PKGNAME)

flatpak-clean:
	rm -rf .flatpak-builder
	rm -rf build-flatpak
	rm -rf repo
	rm -f $(NAME).flatpak

install: $(NAME)
	install -Dm755 $(NAME) "$(DESTDIR)/bin/$(NAME)"
	install -Dm644 third_party/lua/LICENSE "$(DESTDIR)/share/licenses/$(NAME)/Lua-LICENSE.txt"
	install -Dm644 $(META)/$(PKGNAME).desktop "$(DESTDIR)/share/applications/$(PKGNAME).desktop"
	install -Dm644 icon/linux.png "$(DESTDIR)/share/icons/hicolor/256x256/apps/$(PKGNAME).png"

uninstall:
	rm -f "$(DESTDIR)/bin/$(NAME)"
	rm -f "$(DESTDIR)/share/licenses/$(NAME)/Lua-LICENSE.txt"
	rm -f "$(DESTDIR)/share/applications/$(PKGNAME).desktop"
	rm -f "$(DESTDIR)/share/icons/hicolor/256x256/apps/$(PKGNAME).png"

endif
endif

$(NAME): $(OFILES) $(LUA_LIB)
	$(CXX) -o $@ $(ARGS) $^ $(LIBS)

# Re-evaluate identity even for incremental builds; keep the header timestamp
# unchanged when the identity is unchanged (e.g. SOURCE_DATE_EPOCH builds).
.PHONY: build-identity-force
$(BUILD)/build_info.h: build-identity-force | $(BUILD)
	@set -eu; for value in "$$BUILD_REVISION" "$$BUILD_DIRTY" "$$BUILD_DATE" "$$BUILD_DATE_KIND"; do \
	  case "$$value" in ''|*[!a-zA-Z0-9:._+-]*) echo 'Invalid build identity value' >&2; exit 1;; esac; done; \
	  printf '#pragma once\n#define B3_BUILD_REVISION "%s"\n#define B3_BUILD_DIRTY "%s"\n#define B3_BUILD_DATE "%s"\n#define B3_BUILD_DATE_KIND "%s"\n' \
	    "$$BUILD_REVISION" "$$BUILD_DIRTY" "$$BUILD_DATE" "$$BUILD_DATE_KIND" > $@.tmp; \
	  if ! cmp -s $@.tmp $@; then mv $@.tmp $@; else rm $@.tmp; fi

$(BUILD)/src/scripting/cli.o: $(BUILD)/build_info.h

$(BUILD)/%.o: %.cpp $(HFILES) $(wildcard $(LUA_DIR)/*.h) $(BUILD)
	@mkdir -p $(dir $@)
	$(CXX) -c -o $@ $(ARGS) $(INCS) $<

$(LUA_LIB): $(patsubst %.c,$(BUILD)/%.o,$(wildcard $(LUA_DIR)/*.c))
	$(AR) rcs $@ $^

$(BUILD)/$(LUA_DIR)/%.o: $(LUA_DIR)/%.c $(wildcard $(LUA_DIR)/*.h) third_party/lua_cpp.h
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LUA_CFLAGS) -c -o $@ $<

$(BUILD)/icon-windows.o:
	windres $(shell wx-config-static --cppflags) icon/windows.rc $@

$(BUILD):
	for dir in $(SRCS); do mkdir -p $(BUILD)/$$dir; done

clean:
	rm -rf $(BUILD)
	rm -f $(NAME)

.PHONY: test test-firmware pgo pgo-profile
$(BUILD)/tests/session-test: tests/session_test.cpp $(wildcard tests/fixtures/*.inc) $(filter-out $(BUILD)/src/desktop/% $(BUILD)/icon-windows.o,$(OFILES)) $(LUA_LIB)
	@mkdir -p $(dir $@)
	$(CXX) -o $@ $(ARGS) $(INCS) $(filter-out %.inc,$^) $(LIBS)

test: $(NAME) $(BUILD)/tests/session-test
	python3 tests/fixtures/vfp_multiply_reference.py
	python3 tests/fixtures/vfp_add_reference.py
	python3 tests/fixtures/vfp_divide_reference.py
	python3 tests/fixtures/vfp_sqrt_reference.py
	python3 tests/fixtures/vfp_accumulate_reference.py
	python3 tests/test_scripting.py ./$(NAME) ./$(BUILD)/tests/session-test

# Boots dumps given by THREEBEANS_* variables or FIRMWARE_ARGS; see README.md
test-firmware: $(NAME)
	python3 tests/test_firmware.py ./$(NAME) $(FIRMWARE_ARGS)

# Makes a profile from booting the same dumps, with clang, and rebuilds using it; see README.md
PGO := $(BUILD)/pgo
LLVM_PROFDATA ?= llvm-profdata
pgo-profile:
	@$(CXX) --version | grep -q clang || { echo 'make pgo needs CXX to be clang' >&2; exit 1; }
	@$(LLVM_PROFDATA) --version > /dev/null 2>&1 || \
	  { echo 'make pgo needs llvm-profdata from the same LLVM as CXX; see LLVM_PROFDATA in README.md' >&2; exit 1; }
	rm -rf $(PGO)
	$(MAKE) BUILD=$(PGO)/generate NAME=$(PGO)/$(NAME)-generate PGO_ARGS="-fprofile-generate=$(abspath $(PGO))/raw"
	python3 tests/test_firmware.py $(PGO)/$(NAME)-generate --required $(FIRMWARE_ARGS) --dsp-backend 0 --data-cache 0
	python3 tests/test_firmware.py $(PGO)/$(NAME)-generate --required $(FIRMWARE_ARGS) --dsp-backend 1 --data-cache 1
	$(LLVM_PROFDATA) merge -o $(PGO)/$(NAME).profdata $(PGO)/raw/*.profraw
	@echo 'Profile written to $(abspath $(PGO))/$(NAME).profdata'

pgo: pgo-profile
	$(MAKE) BUILD=$(PGO)/use \
	  PGO_ARGS="-fprofile-use=$(abspath $(PGO))/$(NAME).profdata -Wno-profile-instr-unprofiled -Wno-profile-instr-out-of-date"
