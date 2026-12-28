#!/usr/bin/env bash
# Puts ES for Windows in a folder that needs nothing else: emulationstation.exe, data/ and libs/.
# In MSYS2: packaging/windows/gather.sh <build folder> <new folder>. The build needs -DES_LIBS_FOLDER=ON.
set -euo pipefail

build=$1
out=$2
source=$(dirname "$0")/../..
vlc=$MINGW_PREFIX/lib/vlc/plugins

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

mkdir -p "$out/data" "$out/libs/vlc"
cp "$build/emulationstation.exe" "$out/"
cp "$build/es-launcher/libes-launcher.dll" "$out/libs/"
cp "$MINGW_PREFIX/bin/bsdtar.exe" "$out/libs/"   # extracts the emulators: the tar of Windows 10 does not read .7z
cp -r "$build/resources" "$build/locale" "$source/themes" "$source"/config/*.cfg \
    "$source/features/es_features.cfg" "$source/controllers/es_input_batocera.cfg" "$out/data/"

files=("$vlc"/{packetizer,video_chroma}/*.dll)
for plugin in "${plugins[@]}"; do
    if [ -e "$vlc/${plugin}_plugin.dll" ]; then
        files+=("$vlc/${plugin}_plugin.dll")
    else
        echo "VLC has no $plugin"
    fi
done
for file in "${files[@]}"; do
    install -D "$file" "$out/libs/vlc/${file#"$vlc/"}"
done

# the libraries that ES and VLC use, and those that they use
mapfile -t on_demand < <(grep -aoE 'lib[A-Za-z0-9_.+-]+\.dll' "$MINGW_PREFIX/bin/SDL3_image.dll" | sort -u)
todo=("$out/emulationstation.exe" "$out"/libs/{libes-launcher.dll,bsdtar.exe} "${files[@]}")
while [ ${#todo[@]} -gt 0 ]; do
    mapfile -t names < <(LC_ALL=C objdump -p "${todo[@]}" | awk '/DLL Name:/ { print $3 }' | tr -d '\r' | sort -fu)
    todo=()
    # SDL_image only looks for the libraries of WebP and AVIF when it meets such a picture
    names+=("${on_demand[@]}")
    for name in "${names[@]}"; do
        # The one of MSYS2 is Mesa, that draws with the processor: the graphics card has its own in Windows
        [ "${name,,}" != opengl32.dll ] || continue
        # the others are in Windows
        if [ -e "$MINGW_PREFIX/bin/$name" ] && [ ! -e "$out/libs/$name" ]; then
            cp "$MINGW_PREFIX/bin/$name" "$out/libs/"
            todo+=("$out/libs/$name")
        fi
    done
done

# Windows only looks in libs/ for what this list has
{
    echo '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
    echo '<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">'
    echo '  <assemblyIdentity type="win32" name="libs" version="1.0.0.0"/>'
    for file in "$out"/libs/*.dll; do
        echo "  <file name=\"$(basename "$file")\"/>"
    done
    echo '</assembly>'
} > "$out/libs/libs.manifest"

echo "$(find "$out/libs" -maxdepth 1 -name '*.dll' | wc -l) libraries, $(find "$out/libs/vlc" -name '*.dll' | wc -l) plugins of VLC"
du -sh "$out"
