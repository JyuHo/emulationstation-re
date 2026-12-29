#!/usr/bin/env bash
# Puts ES for Windows in a folder that needs nothing else: emulationstation.exe and runtime/ (the DLLs and
# runtime.manifest, data/ for the resources and default theme, libs/ for the VLC plugins and bsdtar).
# In MSYS2: packaging/windows/gather.sh <build folder> <new folder>. The build needs -DES_LIBS_FOLDER=ON.
set -euo pipefail

build=$1
out=$2
source=$(dirname "$0")/../..
vlc=$MINGW_PREFIX/lib/vlc/plugins

runtime=$out/runtime
libs=$runtime/libs

# What VLC needs to show the videos of the games. The rest is for its own window, discs, streams...
plugins=(
    access/libfilesystem
    audio_filter/lib{audio_format,equalizer,samplerate,scaletempo,simple_channel_mixer,speex_resampler,trivial_channel_mixer,ugly_resampler}
    audio_mixer/lib{float,integer}_mixer
    audio_output/lib{directsound,mmdevice,waveout}
    codec/lib{adpcm,aom,araw,avcodec,d3d11va,dav1d,dxva2,faad,flac,g711,lpcm,mpg123,opus,rawvideo,theora,uleaddvaudio,vorbis,vpx}
    d3d11/libdirect3d11_filters
    d3d9/libdirect3d9_filters
    demux/lib{asf,avi,es,flacsys,mkv,mp4,ogg,ps,ts,wav}
    logger/libconsole_logger
    stream_filter/lib{cache_block,cache_read,prefetch}
    video_filter/lib{deinterlace,fps}
    video_output/lib{vdummy,vmem}
)

mkdir -p "$runtime/data" "$libs/vlc"
cp "$build/emulationstation.exe" "$out/"
cp "$build/es-launcher/libes-launcher.dll" "$runtime/"
cp "$MINGW_PREFIX/bin/bsdtar.exe" "$libs/"   # extracts the emulators: the tar of Windows 10 does not read .7z
cp -r "$build/resources" "$build/locale" "$source/themes" "$source"/config/*.cfg \
    "$source/config/rom_folders.txt" "$source/features/es_features.cfg" \
    "$source/controllers/es_input_batocera.cfg" "$runtime/data/"

files=("$vlc"/{packetizer,video_chroma}/*.dll)
for plugin in "${plugins[@]}"; do
    if [ -e "$vlc/${plugin}_plugin.dll" ]; then
        files+=("$vlc/${plugin}_plugin.dll")
    else
        echo "VLC has no $plugin"
    fi
done
for file in "${files[@]}"; do
    install -D "$file" "$libs/vlc/${file#"$vlc/"}"
done

# The libraries that ES and VLC use, and those that they use: next to emulationstation.exe in runtime/, listed in
# runtime.manifest so that Windows loads them from there.
mapfile -t on_demand < <(grep -aoE 'lib[A-Za-z0-9_.+-]+\.dll' "$MINGW_PREFIX/bin/SDL3_image.dll" | sort -u)
todo=("$out/emulationstation.exe" "$runtime/libes-launcher.dll" "${files[@]}")
while [ ${#todo[@]} -gt 0 ]; do
    mapfile -t names < <(LC_ALL=C objdump -p "${todo[@]}" | awk '/DLL Name:/ { print $3 }' | tr -d '\r' | sort -fu)
    todo=()
    # SDL_image only looks for the libraries of WebP and AVIF when it meets such a picture
    names+=("${on_demand[@]}")
    for name in "${names[@]}"; do
        # The one of MSYS2 is Mesa, that draws with the processor: the graphics card has its own in Windows
        [ "${name,,}" != opengl32.dll ] || continue
        # the others are in Windows
        if [ -e "$MINGW_PREFIX/bin/$name" ] && [ ! -e "$runtime/$name" ]; then
            cp "$MINGW_PREFIX/bin/$name" "$runtime/"
            todo+=("$runtime/$name")
        fi
    done
done

# bsdtar is a child program: it has no runtime.manifest, so its DLLs stay next to it in runtime/libs/
todo=("$libs/bsdtar.exe")
while [ ${#todo[@]} -gt 0 ]; do
    mapfile -t names < <(LC_ALL=C objdump -p "${todo[@]}" | awk '/DLL Name:/ { print $3 }' | tr -d '\r' | sort -fu)
    todo=()
    for name in "${names[@]}"; do
        [ "${name,,}" != opengl32.dll ] || continue
        if [ -e "$MINGW_PREFIX/bin/$name" ] && [ ! -e "$libs/$name" ]; then
            cp "$MINGW_PREFIX/bin/$name" "$libs/"
            todo+=("$libs/$name")
        fi
    done
done

# Windows only looks in runtime/ for what this private assembly lists
{
    echo '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
    echo '<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">'
    echo '  <assemblyIdentity type="win32" name="runtime" version="1.0.0.0"/>'
    for file in "$runtime"/*.dll; do
        echo "  <file name=\"$(basename "$file")\"/>"
    done
    echo '</assembly>'
} > "$runtime/runtime.manifest"

echo "$(find "$runtime" -maxdepth 1 -name '*.dll' | wc -l) libraries, $(find "$libs/vlc" -name '*.dll' | wc -l) plugins of VLC"
du -sh "$out"
