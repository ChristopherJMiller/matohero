#!/bin/sh
# The package (port/package/package.sh) on other distributions, in Docker (docs/linux.md 4.5): each distribution's
# own i386 libraries, a private Xvfb inside the container, the game folder read only, no network, no sound.
#
#   port/package/distrotest.sh image DIST                 build the image bh-pkgtest:DIST (once)
#   port/package/distrotest.sh start DIST PKG GAME OUT    start the package's launcher in a container
#   port/package/distrotest.sh shot DIST NAME             OUT/NAME.png (the whole screen)
#   port/package/distrotest.sh key DIST KEY [HOLD]        a key (xdotool's names), held HOLD seconds (0.15)
#   port/package/distrotest.sh run DIST CMD...            a command in the container (as the game's user)
#   port/package/distrotest.sh stop DIST                  end the container (the game with it)
#
# DIST: debian11 (glibc 2.31), debian12 (2.36), debian13 (2.41) or ubuntu2404 (2.39). The image is the official one
# (pinned by digest) with only what the package's README asks of the system, 32-bit, from the distribution's own
# archive: libc6, the Vulkan loader, Mesa's Vulkan drivers (lavapipe) and libX11, libXext, libXi, and what those
# depend on; /pkgs.txt in the image lists every i386 package that brought (`run DIST cat /pkgs.txt`).
#
# The container (bh-pkgtest-DIST) runs as the calling user, without network: PKG (the package folder) at
# /opt/bionicle-heroes and GAME (a Windows install's folder) at /game, both read only; OUT (a scratch folder) at
# /out, also its HOME, so the launcher's XDG folders (user folder, saves, DXVK's cache) are OUT/home/.local/...,
# never a real user's; OUT/game.log the game's output. The X server and the test tools (Xvfb, xdotool, xwd) are the
# host's, from the store (mounted read only at /nix/store: none of the game's libraries come from there); the game
# sees only the distribution's libraries and the package's. The game runs windowed (BH_WINDOWED=1) on a 1024x768
# screen (its window in the top left corner), with SDL's dummy audio driver, lavapipe (VK_DRIVER_FILES) and no core
# dumps. Run it in the dev shell (xdotool, xwd, magick).
set -e
cmd=$1
dist=$2
name=bh-pkgtest-$dist
case $dist in
debian11)
    base=debian:bullseye@sha256:6f519a81440354a85eb592c5f32109ab80605f6b892455983a6f618bf87fabe9
    # bullseye-security's files moved to archive.debian.org when its LTS ended (the image has its updates, and
    # an i386 library must be the same version as the image's amd64 one).
    sources="printf '%s\\n' 'deb http://deb.debian.org/debian bullseye main' \\
        'deb http://deb.debian.org/debian bullseye-updates main' \\
        'deb http://archive.debian.org/debian-security bullseye-security main' > /etc/apt/sources.list" ;;
debian12)
    base=debian:bookworm@sha256:b67460dbc208490b4a9bc304fbf64bdbba683ac535343686e2fe5639eeffd9e6
    sources=true ;;
debian13)
    base=debian:trixie@sha256:db311a288aef4e4e0a3c2c1de9a948150774c7a16ac449fc117c899faff8902c
    sources=true ;;
ubuntu2404)
    base=ubuntu:24.04@sha256:541f4bc68ba6724c7bbf055e3f8e9fd1be134f690a5521a22e7904249ed82f09
    sources=true ;;
*) echo "distrotest.sh: DIST is debian11, debian12, debian13 or ubuntu2404" >&2; exit 1 ;;
esac
tool() { readlink -f "$(command -v "$1")"; }

case $cmd in
image)
    # docker run and commit (this Docker has no builder).
    docker rm -f "$name-image" >/dev/null 2>&1 || true
    docker run --name "$name-image" "$base" sh -ec "
        $sources
        dpkg --add-architecture i386
        apt-get update -q -o Acquire::Check-Valid-Until=false
        DEBIAN_FRONTEND=noninteractive apt-get install -y -q --no-install-recommends \\
            libc6:i386 libvulkan1:i386 mesa-vulkan-drivers:i386 libx11-6:i386 libxext6:i386 libxi6:i386
        dpkg-query -W -f '\${Package}:\${Architecture} \${Version}\n' | grep ':i386 ' > /pkgs.txt
        rm -rf /var/lib/apt/lists/*"
    docker commit "$name-image" "bh-pkgtest:$dist" >/dev/null
    docker rm "$name-image" >/dev/null
    docker run --rm "bh-pkgtest:$dist" sh -c 'cat /pkgs.txt; ldd --version | head -1' ;;
start)
    pkg=$(cd "$3" && pwd)
    game=$(cd "$4" && pwd)
    mkdir -p "$5/home"
    out=$(cd "$5" && pwd)
    icd=$(docker run --rm "bh-pkgtest:$dist" sh -c 'ls /usr/share/vulkan/icd.d/lvp_icd.i686.json /usr/share/vulkan/icd.d/lvp_icd.json 2>/dev/null | head -1')
    docker run -d --name "$name" --network none --ulimit core=0 --user "$(id -u):$(id -g)" -e HOME=/out/home \
        -v "$pkg:/opt/bionicle-heroes:ro" -v "$game:/game:ro" -v "$out:/out" -v /nix/store:/nix/store:ro \
        "bh-pkgtest:$dist" sh -c "
            $(tool Xvfb) :1 -screen 0 1024x768x24 -nolisten tcp > /out/xvfb.log 2>&1 &
            sleep 2
            DISPLAY=:1 BH_WINDOWED=1 BH_KEEP_ACTIVE=1 SDL_AUDIO_DRIVER=dummy VK_DRIVER_FILES=$icd \
                VK_ICD_FILENAMES=$icd /opt/bionicle-heroes/bionicle-heroes /game > /out/game.log 2>&1
            echo \"distrotest: exit \$?\" >> /out/game.log" ;;
shot)
    out=$(docker inspect -f '{{range .Mounts}}{{if eq .Destination "/out"}}{{.Source}}{{end}}{{end}}' "$name")
    docker exec -e DISPLAY=:1 "$name" "$(tool xwd)" -root -silent -out "/out/$3.xwd"
    magick "$out/$3.xwd" "$out/$3.png"
    rm -f "$out/$3.xwd"
    echo "$out/$3.png" ;;
key)
    x=$(tool xdotool)
    # No window manager: the game's window takes the keys only with the focus (as tools/playgame --linux).
    docker exec -e DISPLAY=:1 "$name" sh -c "w=\$($x search --onlyvisible --name BIONICLE | head -1);
        [ -n \"\$w\" ] && $x windowfocus \$w; $x keydown $3; sleep ${4:-0.15}; $x keyup $3" ;;
run)
    shift 2
    docker exec -e DISPLAY=:1 "$name" "$@" ;;
stop)
    docker rm -f "$name" >/dev/null ;;
*) echo "distrotest.sh: image, start, shot, key, run or stop" >&2; exit 1 ;;
esac
