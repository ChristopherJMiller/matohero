{
  description = "BIONICLE Heroes (PC, 2006) decompilation dev shell";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  # Rust for the plugin SDK (sdk/, nix/rust.nix)
  inputs.rust-overlay = { url = "github:oxalica/rust-overlay"; inputs.nixpkgs.follows = "nixpkgs"; };

  outputs = { self, nixpkgs, rust-overlay }:
    let
      systems = [ "x86_64-linux" ];
      forAll = f: nixpkgs.lib.genAttrs systems (system: f (import nixpkgs {
        inherit system;
        config.allowUnfree = true;
      }));
    in {
      devShells = forAll (pkgs: {
        default = pkgs.mkShell {
          # The plugin SDK's Rust toolchain and linkers
          # and the game's Linux i686 compilers (cmake/clang-linux-i686.cmake, nix/linux32.nix)
          inputsFrom = [
            (import ./nix/rust.nix { inherit pkgs; rust-bin = rust-overlay.lib.mkRustBin { } pkgs; })
            (import ./nix/linux32.nix { inherit pkgs; })
          ];

          packages = with pkgs; [
            # Disassembly / decompilation
            ghidra
            rizin
            imhex

            # Binary inspection (llvm-objdump understands PE/COFF natively)
            binutils
            llvmPackages.bintools-unwrapped
            upx

            # Debugging the Linux builds (docs/64bit.md 5: watchpoints, a heap walk at a crash)
            gdb

            # Unpacking the retail media
            p7zip
            unshield     # InstallShield .cab
            cabextract
            msitools
            unar         # RAR (p7zip in nixpkgs is built without it)

            # The clang build (docs/clang.md): clang-cl; lld-link and llvm-lib are in
            # bintools-unwrapped above
            llvmPackages.clang-unwrapped
            cmake
            ninja

            # Running the game / the period MSVC toolchain
            wineWow64Packages.stable  # cached; runs 32-bit PEs via new WoW64 mode
            xvfb-run     # headless runs of the game (tools/rungame --headless)
            xwd
            imagemagick
            xdotool

            # Scripting
            (python3.withPackages (ps: with ps; [ pefile capstone lief ]))

            # PS2 prototype debug info (.mdebug): stdump, uncc
            (pkgs.callPackage ./nix/ccc.nix { })
          ];

          # analyzeHeadless isn't on PATH; scripts use $GHIDRA_INSTALL_DIR/support/analyzeHeadless
          GHIDRA_INSTALL_DIR = "${pkgs.ghidra}/lib/ghidra";

          # Prebuilt wheels in .venv (reccmp's pydemumble) need libstdc++.
          LD_LIBRARY_PATH = pkgs.lib.makeLibraryPath [ pkgs.stdenv.cc.cc.lib ];

          shellHook = ''
            # reccmp isn't in nixpkgs: keep it in a venv layered over the nix python.
            # Only from the repo root (where requirements.txt lives).
            if [ -f requirements.txt ] && [ -f flake.nix ]; then
              if [ ! -f .venv/.requirements ] || ! cmp -s requirements.txt .venv/.requirements; then
                python3 -m venv --system-site-packages .venv
                .venv/bin/pip install -q -r requirements.txt && cp requirements.txt .venv/.requirements
              fi
              export PATH="$PWD/.venv/bin:$PATH"
            fi
            echo "bionicle-heroes decomp shell — game files live in ./orig (gitignored)"
          '';
        };
      });
    };
}
