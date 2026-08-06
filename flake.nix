{
  description = "ClanLib game SDK development files";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs?ref=nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs = { self, nixpkgs, flake-utils }:
    flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = nixpkgs.legacyPackages.${system};
      in {
        packages = rec {
          default = clanlib;

          clanlib = pkgs.stdenv.mkDerivation {
            pname = "clanlib";
            version = "1.0.0";

            src = nixpkgs.lib.cleanSource ./.;

            enableParallelBuilding = true;

            preConfigure = "./autogen.sh";

            configureFlags = [
              "--enable-clanGL"
              "--enable-clanDisplay"
              "--enable-clanGUI"
              "--enable-clanSound"
              "--enable-clanNetwork"
              "--enable-clanMikMod"
              "--enable-clanVorbis"
              "--enable-docs=no"
            ];

            nativeBuildInputs = with pkgs; [
              autoconf
              automake
              gcc
              libtool
              perl
              pkg-config
            ];

            buildInputs = with pkgs; [
              SDL
              SDL_gfx
              alsa-lib
              libjpeg
              libmikmod
              libogg
              libpng
              libvorbis
              libxi
              libxmu
              libxxf86vm
              libXext
              zlib
            ];

            propagatedBuildInputs = with pkgs; [
              xorgproto
              libx11
              libGL
              libGLU
            ];

            meta = with pkgs.lib; {
              description = "ClanLib 1.0 game development library (modern Linux GLX fixes)";
              platforms = platforms.linux;
            };
          };

          # Build every example and install data so relative paths work.
          # Layout mirrors the source tree:
          #   $out/share/clanlib-examples/Examples/<Name>/...
          #   $out/share/clanlib-examples/Resources/...
          # Binaries live in $out/libexec; $out/bin has wrappers that cd into
          # the matching Examples/<Name> directory before exec.
          examples = pkgs.stdenv.mkDerivation {
            pname = "clanlib-examples";
            version = "1.0.0";

            src = nixpkgs.lib.cleanSource ./.;

            enableParallelBuilding = true;

            nativeBuildInputs = with pkgs; [
              pkg-config
              gcc
              makeWrapper
            ];

            buildInputs = [
              clanlib
            ] ++ (with pkgs; [
              libGL
              libGLU
              libx11
              libxxf86vm
              libXext
              libxi
              xorgproto
              zlib
              libpng
              libjpeg
              alsa-lib
              libmikmod
              libogg
              libvorbis
            ]);

            buildPhase = ''
              runHook preBuild

              export PKG_CONFIG_PATH="${clanlib}/lib/pkgconfig''${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
              export LD_LIBRARY_PATH="${clanlib}/lib''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

              resolve_pc() {
                local name="$1"
                if pkg-config --exists "''${name}-1.0" 2>/dev/null; then
                  echo "''${name}-1.0"
                elif pkg-config --exists "$name" 2>/dev/null; then
                  echo "$name"
                else
                  return 1
                fi
              }

              share="$out/share/clanlib-examples"
              libexec="$out/libexec/clanlib-examples"
              mkdir -p "$share" "$libexec" "$out/bin"

              # Shared GUI/resources used via ../../Resources/... from example dirs
              if [ -d Resources ]; then
                cp -a Resources "$share/"
              fi

              built=0
              skipped=0
              failed=0

              for mak in Examples/*/Makefile; do
                [ -f "$mak" ] || continue
                dir=$(dirname "$mak")
                name=$(basename "$dir")

                case "$name" in
                  Examples.xcode*|.*) continue ;;
                esac

                bin=$(sed -n 's/^EXAMPLE_BIN=//p' "$mak" | head -1 | tr -d ' \t\r')
                libs_line=$(sed -n 's/^LIBS=//p' "$mak" | head -1)
                [ -n "$bin" ] || bin=$(echo "$name" | tr '[:upper:]' '[:lower:]')

                srcs=""
                shopt -s nullglob
                for f in "$dir"/*.cpp; do srcs="$srcs $f"; done
                for f in "$dir"/sources/*.cpp "$dir"/Sources/*.cpp; do
                  srcs="$srcs $f"
                done
                # GUIStyle and similar with nested sources
                for f in "$dir"/*/*.cpp "$dir"/*/*/*.cpp; do
                  case "$f" in
                    *.cpp) srcs="$srcs $f" ;;
                  esac
                done
                shopt -u nullglob

                # Deduplicate sources
                srcs=$(echo $srcs | tr ' ' '\n' | sort -u | tr '\n' ' ')

                if [ -z "$(echo $srcs)" ]; then
                  echo "SKIP $name (no .cpp sources)"
                  skipped=$((skipped + 1))
                  continue
                fi

                pc_pkgs=""
                missing=""
                for lib in $libs_line; do
                  if pc=$(resolve_pc "$lib"); then
                    pc_pkgs="$pc_pkgs $pc"
                  else
                    missing="$missing $lib"
                  fi
                done

                if [ -n "$missing" ]; then
                  echo "SKIP $name (missing modules:$missing)"
                  skipped=$((skipped + 1))
                  continue
                fi

                CFLAGS_EX=$(pkg-config --cflags $pc_pkgs)
                LIBS_EX=$(pkg-config --libs $pc_pkgs)

                outname="clanlib-$(echo "$bin" | tr '[:upper:]' '[:lower:]' | tr -d ' ')"
                echo "=== Building $name -> $outname ==="

                # Install example data next to a stable path so relative loads work.
                # From $share/Examples/$name, ../../Resources -> $share/Resources
                datadir="$share/Examples/$name"
                mkdir -p "$datadir"
                # Copy everything except build products / VCS
                cp -a "$dir"/. "$datadir/" 2>/dev/null || true
                # Drop sources from the data dir copy is fine; keep assets.
                # (cpp/h stay but are harmless)

                # Some examples expect GUIStyleSilver as a local symlink/dir
                if [ -d "$share/Resources/GUIStyleSilver" ]; then
                  if [ ! -e "$datadir/GUIStyleSilver" ]; then
                    ln -sfn ../../Resources/GUIStyleSilver "$datadir/GUIStyleSilver"
                  fi
                fi

                # shellcheck disable=SC2086
                if $CXX -o "$libexec/$outname" $CFLAGS_EX -I"$dir" $srcs \
                    $LIBS_EX -lGL -lGLU -lX11 -lXxf86vm -lXext -lXi -lpng -ljpeg -lz \
                    -lmikmod -lvorbis -logg -lasound 2>"$libexec/.$outname.log"; then
                  # Wrapper: run with cwd = example data directory
                  makeWrapper "$libexec/$outname" "$out/bin/$outname" \
                    --run "cd '$datadir'" \
                    --prefix LD_LIBRARY_PATH : "${clanlib}/lib"
                  built=$((built + 1))
                  rm -f "$libexec/.$outname.log"
                else
                  echo "FAIL $name"
                  cat "$libexec/.$outname.log" || true
                  failed=$((failed + 1))
                  rm -f "$libexec/$outname"
                fi
              done

              echo ""
              echo "Examples summary: built=$built skipped=$skipped failed=$failed"
              for must in clanlib-minimum clanlib-basic2d clanlib-glcube clanlib-initdisplay; do
                if [ ! -x "$out/bin/$must" ]; then
                  echo "Required example missing: $must"
                  exit 1
                fi
              done

              runHook postBuild
            '';

            installPhase = ''
              runHook preInstall

              # Graphical ClanLib launcher (default for nix run .)
              export PKG_CONFIG_PATH="${clanlib}/lib/pkgconfig''${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
              pc_pkgs=""
              for lib in clanApp clanCore clanDisplay clanGL clanGUI clanGUIStyleSilver; do
                if pkg-config --exists "''${lib}-1.0" 2>/dev/null; then
                  pc_pkgs="$pc_pkgs ''${lib}-1.0"
                elif pkg-config --exists "$lib" 2>/dev/null; then
                  pc_pkgs="$pc_pkgs $lib"
                fi
              done
              CFLAGS_L=$(pkg-config --cflags $pc_pkgs)
              LIBS_L=$(pkg-config --libs $pc_pkgs)
              # shellcheck disable=SC2086
              $CXX -o $out/libexec/clanlib-examples/clanlib-examples                 $CFLAGS_L ${./Utilities/clanlib_examples_launcher.cpp}                 $LIBS_L -lGL -lGLU -lX11 -lXxf86vm -lXext -lXi                 || { echo "Failed to build graphical launcher"; exit 1; }

              # Wrapper so GUI theme path resolves; cwd is share root
              makeWrapper $out/libexec/clanlib-examples/clanlib-examples $out/bin/clanlib-examples                 --run "cd '$out/share/clanlib-examples'"                 --prefix LD_LIBRARY_PATH : "${clanlib}/lib"                 --set CLANLIB_EXAMPLES_BIN "$out/bin"

              # Optional text UI fallback
              install -Dm755 ${./Utilities/clanlib-examples-menu.sh} $out/bin/clanlib-examples-tui

              mkdir -p $out/share/doc/clanlib-examples
              {
                echo "ClanLib example binaries (wrappers set cwd to data dirs):"
                ls -1 $out/bin 2>/dev/null || true
                echo ""
                echo "Data root: $out/share/clanlib-examples"
                echo ""
                echo "Graphical menu:  nix run .     (or clanlib-examples)"
                echo "Text menu:       clanlib-examples-tui"
                echo "List examples:   clanlib-examples --list"
              } > $out/share/doc/clanlib-examples/README
              runHook postInstall
            '';

            meta = with pkgs.lib; {
              description = "ClanLib 1.0 example programs with data (all modules)";
              platforms = platforms.linux;
            };
          };
        };

        apps = {
          default = {
            type = "app";
            program = "${self.packages.${system}.examples}/bin/clanlib-examples";
          };
          examples = {
            type = "app";
            program = "${self.packages.${system}.examples}/bin/clanlib-examples";
          };
        };
      }
    );
}
