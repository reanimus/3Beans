{
  description = "3Beans, a low-level 3DS emulator (macOS)";

  # Same channel the CI build-mac job uses (see .github/workflows/autobuild.yml)
  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixpkgs-25.05-darwin";
  };

  outputs =
    { self, nixpkgs }:
    let
      systems = [
        "aarch64-darwin"
        "x86_64-darwin"
      ];
      eachSystem = f: nixpkgs.lib.genAttrs systems (system: f system);

      # Static, Cocoa-build of wxWidgets 3.3.2 cloned with --recursive by CI;
      # the official release tarball bundles the third-party sources, so
      # --disable-sys-libs keeps the build fully self-contained.
      mkWxWidgets =
        pkgs:
        pkgs.stdenv.mkDerivation (finalAttrs: {
          pname = "wxmac-static";
          version = "3.3.2";

          src = pkgs.fetchurl {
            url = "https://github.com/wxWidgets/wxWidgets/releases/download/v${finalAttrs.version}/wxWidgets-${finalAttrs.version}.tar.bz2";
            hash = "sha256-UKKMtmjeR7DgBs1uvtjPT3bBysYRb7PJeMREeCGRA/I=";
          };

          nativeBuildInputs = [ pkgs.pkg-config ];

          configureFlags = [
            "--disable-sys-libs"
            "--disable-shared"
            "--disable-tests"
            "--without-libcurl"
          ];

          enableParallelBuilding = true;

          meta = {
            description = "wxWidgets (Cocoa, static) built for 3Beans";
            homepage = "https://www.wxwidgets.org";
            license = pkgs.lib.licenses.wxWindows;
            platforms = pkgs.lib.platforms.darwin;
          };
        });

      # A profile from `make pgo-profile`, which only an impure evaluation can see
      pgoProfile =
        let
          path = builtins.getEnv "THREEBEANS_PROFILE";
        in
        if path == "" then null else builtins.path { inherit path; name = "3beans.profdata"; };

      mkThreebeans =
        pkgs:
        { pgo ? false }:
        pkgs.stdenv.mkDerivation (finalAttrs: {
          pname = if pgo then "3beans-pgo" else "3beans";
          version = "unstable";

          src = pkgs.lib.cleanSourceWith {
            src = self;
            filter = path: type:
              let
                relative = pkgs.lib.removePrefix "${self}/" (toString path);
                root = builtins.head (pkgs.lib.splitString "/" relative);
              in
              pkgs.lib.cleanSourceFilter path type
              && !(builtins.elem root [ "build" "reference" "3beans" "result" ]);
          };

          nativeBuildInputs = [ pkgs.pkg-config ];

          buildInputs = [
            pkgs.portaudio
            pkgs.libepoxy
            pkgs.libpng
            finalAttrs.wxWidgets
          ];

          # Extra passthrough input so devShells can reuse this derivation
          wxWidgets = mkWxWidgets pkgs;

          # The Makefile defaults to g++, which is not in the Nix stdenv
          makeFlags = [
            "CXX=${pkgs.stdenv.cc.targetPrefix}c++"
          ];
          # The filtered source has no .git; preserve flake provenance explicitly.
          BUILD_REVISION = self.rev or (pkgs.lib.removeSuffix "-dirty" (self.dirtyRev or "unknown"));
          BUILD_DIRTY = if self ? rev then "clean" else if self ? dirtyRev then "dirty" else "unknown";
          SOURCE_DATE_EPOCH = toString (self.lastModified or 0);

          # The profile-optimised variant has nothing to build from without a profile
          preBuild = pkgs.lib.optionalString pgo (
            if pgoProfile == null then ''
              echo 'Set THREEBEANS_PROFILE to the absolute path of a profile from' >&2
              echo '`make pgo-profile` and build with --impure, or use `nix run .#pgo`.' >&2
              exit 1
            '' else ''
              makeFlagsArray+=("PGO_ARGS=-fprofile-use=${pgoProfile} -Wno-profile-instr-unprofiled -Wno-profile-instr-out-of-date")
            ''
          );

          enableParallelBuilding = true;
          doCheck = true;
          nativeCheckInputs = [ pkgs.python3 ];
          checkPhase = ''
            runHook preCheck
            make test
            runHook postCheck
          '';

          installPhase = ''
            runHook preInstall
            install -Dm755 3beans $out/bin/3beans
            install -Dm644 third_party/lua/LICENSE $out/share/licenses/3beans/Lua-LICENSE.txt
            runHook postInstall
          '';

          meta = {
            description = "A low-level 3DS emulator";
            homepage = "https://github.com/Hydr8gon/3Beans";
            license = pkgs.lib.licenses.gpl3Plus;
            platforms = pkgs.lib.platforms.darwin;
            mainProgram = "3beans";
          };
        });
    in
    {
      packages = eachSystem (
        system:
        let
          pkgs = import nixpkgs { inherit system; };
          threebeans = mkThreebeans pkgs { };
        in
        {
          default = threebeans;
          "3beans" = threebeans;
          "3beans-pgo" = mkThreebeans pkgs { pgo = true; };
          "wxmac-static" = threebeans.wxWidgets;
        }
      );

      # `nix run .#pgo -- <dumps as for test_firmware.py>` profiles in the checkout, then builds 3beans-pgo
      apps = eachSystem (
        system:
        let
          pkgs = import nixpkgs { inherit system; };
          script = pkgs.writeShellScript "3beans-pgo" ''
            set -eu
            if [ ! -f flake.nix ] || [ ! -f tests/test_firmware.py ]; then
              echo 'Run this from a 3Beans checkout.' >&2
              exit 1
            fi
            args=
            for arg in "$@"; do args="$args $(printf '%q' "$arg")"; done
            nix develop . -c make -j"$(getconf _NPROCESSORS_ONLN)" pgo-profile FIRMWARE_ARGS="$args"
            THREEBEANS_PROFILE="$PWD/build/pgo/3beans.profdata" nix build '.#3beans-pgo' --impure
            echo 'Built ./result/bin/3beans with the profile.'
          '';
        in
        {
          pgo = {
            type = "app";
            program = "${script}";
          };
        }
      );

      devShells = eachSystem (
        system:
        let
          pkgs = import nixpkgs { inherit system; };
        in
        {
          default = pkgs.mkShell {
            inputsFrom = [ (mkThreebeans pkgs { }) ];
            # llvm-profdata for `make pgo`, from the same LLVM as the stdenv's clang
            packages = [ pkgs.llvmPackages.llvm ];
          };
        }
      );
    };
}
