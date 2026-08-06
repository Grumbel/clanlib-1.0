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

            # Prefer OpenGL + X11 display; keep SDL available as optional target.
            configureFlags = [
              "--enable-clanGL"
              "--enable-clanDisplay"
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

            # Ensure pkg-config files are usable by the examples package.
            postInstall = ''
              mkdir -p $out/lib/pkgconfig
            '';

            meta = with pkgs.lib; {
              description = "ClanLib 1.0 game development library (modern Linux GLX fixes)";
              platforms = platforms.linux;
            };
          };

          # Build a representative set of examples so GLX can be tested.
          examples = pkgs.stdenv.mkDerivation {
            pname = "clanlib-examples";
            version = "1.0.0";

            src = nixpkgs.lib.cleanSource ./.;

            nativeBuildInputs = with pkgs; [
              pkg-config
              gcc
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
            ]);

            # Examples use a simple Makefile that expects pkg-config for clan*-1.0.
            # Generate Makefile.conf from the installed library and build a subset.
            buildPhase = ''
              runHook preBuild

              export PKG_CONFIG_PATH="${clanlib}/lib/pkgconfig:$PKG_CONFIG_PATH"
              export LD_LIBRARY_PATH="${clanlib}/lib:$LD_LIBRARY_PATH"

              # Sanity-check that clanGL is available
              pkg-config --exists clanGL-1.0 || pkg-config --exists clanGL || {
                echo "clanGL pkg-config not found; listing:"
                ls -la ${clanlib}/lib/pkgconfig/ || true
                exit 1
              }

              CLAN_CFLAGS=$(pkg-config --cflags clanApp-1.0 clanCore-1.0 clanDisplay-1.0 clanGL-1.0 2>/dev/null \
                || pkg-config --cflags clanApp clanCore clanDisplay clanGL)
              CLAN_LIBS=$(pkg-config --libs clanApp-1.0 clanCore-1.0 clanDisplay-1.0 clanGL-1.0 2>/dev/null \
                || pkg-config --libs clanApp clanCore clanDisplay clanGL)

              # Minimal examples that exercise window creation / GLX
              EXAMPLES_TO_BUILD="Minimum InitDisplay Basic2D GLCube"

              mkdir -p $out/bin
              for ex in $EXAMPLES_TO_BUILD; do
                if [ -d Examples/$ex ]; then
                  echo "=== Building example: $ex ==="
                  pushd Examples/$ex >/dev/null
                  # Find the main .cpp (usually one primary source)
                  srcs=$(ls *.cpp 2>/dev/null || true)
                  if [ -z "$srcs" ]; then
                    echo "No .cpp in $ex, skipping"
                    popd >/dev/null
                    continue
                  fi
                  outname=$(echo "$ex" | tr '[:upper:]' '[:lower:]')
                  # shellcheck disable=SC2086
                  $CXX $CLAN_CFLAGS -I. $srcs -o $out/bin/clanlib-$outname $CLAN_LIBS -lGL -lGLU -lX11 -lXxf86vm -lXext -lXi || {
                    echo "Failed to build $ex"
                    exit 1
                  }
                  popd >/dev/null
                fi
              done

              runHook postBuild
            '';

            installPhase = ''
              runHook preInstall
              # binaries already placed in $out/bin during buildPhase
              mkdir -p $out/share/doc/clanlib-examples
              echo "ClanLib example binaries for GLX testing:" > $out/share/doc/clanlib-examples/README
              ls -1 $out/bin >> $out/share/doc/clanlib-examples/README
              runHook postInstall
            '';

            meta = with pkgs.lib; {
              description = "ClanLib 1.0 example programs (GLX test suite)";
              platforms = platforms.linux;
            };
          };
        };

        # Convenience: build both library and examples
        apps.default = {
          type = "app";
          program = "${self.packages.${system}.examples}/bin/clanlib-basic2d";
        };
      }
    );
}
