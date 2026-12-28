#!/usr/bin/env bash
# Captures the documentation images of the running plugin in docs/images.
#
# Runs the real editor + processor (tests/DocShotHost.cpp, target
# AdvancedSaturatorDocShotHost) on a private Xvfb display, feeds it a synthetic
# drum loop, drives the mouse with xdotool and grabs the screen with
# ImageMagick `import` (stills) and ffmpeg x11grab (GIF).
#
# Usage: tools/capture_screenshots.sh [build-dir] [out-dir]
# Needs: a build with -DADVANCED_SATURATOR_BUILD_TESTS=ON, Xvfb, xdotool,
#        ImageMagick and ffmpeg.
set -euo pipefail
cd "$(dirname "$0")/.."
host="${1:-build}/tests/AdvancedSaturatorDocShotHost"
out="${2:-docs/images}"
[ -x "$host" ] || { echo "missing $host (build target AdvancedSaturatorDocShotHost)"; exit 1; }
mkdir -p "$out"
work="$(mktemp -d)"
W=1120 H=700

export DISPLAY=:$((90 + RANDOM % 100)) HOME="$work" DOC_SHOT_SECONDS=90
Xvfb "$DISPLAY" -screen 0 ${W}x${H}x24 -nolisten tcp >/dev/null 2>&1 &
xvfb_pid=$!
host_pid=
trap 'kill $host_pid $xvfb_pid 2>/dev/null || true; rm -rf "$work"' EXIT
sleep 1

start() { printf '%s\n' "$@" > "$work/scene"; "$host" "$work/scene" >/dev/null 2>&1 & host_pid=$!; park; sleep 4; }
stop() { kill $host_pid; wait $host_pid 2>/dev/null || true; host_pid=; }
park() { xdotool mousemove $((W - 1)) 45; }
click() { xdotool mousemove "$1" "$2"; sleep 0.5; xdotool click 1; }
shot() { sleep 1; import -window root "$out/$1.png"; echo "  $out/$1.png"; }
# drag x0 y0 x1 y1 : in 20 small steps, the way a hand does it
drag() {
    xdotool mousemove "$1" "$2"; sleep 0.4; xdotool mousedown 1
    for i in $(seq 1 20); do
        xdotool mousemove $(( $1 + ($3 - $1) * i / 20 )) $(( $2 + ($4 - $2) * i / 20 )); sleep 0.04
    done
    sleep 0.4; xdotool mouseup 1
}

echo "capturing:"
start bands=3 x1_freq=150 x2_freq=2500 b1_style=14 b1_drive=45 b2_style=7 b2_drive=62 b3_style=10 b3_drive=40 \
      mod1_source=5 mod1_target=17 mod1_amount=22 mod2_source=1 mod2_target=19 mod2_amount=30
click 420 230; park
shot plugin-screenshot
stop

start bands=6 x1_freq=80 x2_freq=220 x3_freq=800 x4_freq=2600 x5_freq=7000 b1_style=15 b1_drive=52 b2_style=1 b2_drive=45 \
      b3_style=7 b3_drive=60 b4_style=18 b4_drive=70 b5_style=4 b5_drive=55 b6_style=10 b6_drive=35 b4_slam=1 \
      lfo1_shape=7 lfo1_sync=1 mod1_source=1 mod1_target=49 mod1_amount=-25 mod2_source=6 mod2_target=17 mod2_amount=30 mod3_source=9 mod3_target=99 mod3_amount=15
click 510 230; park
shot six-bands
stop

start b1_style=1 b1_drive=30
ffmpeg -loglevel error -y -f x11grab -framerate 10 -video_size ${W}x${H} -t 14 -i "$DISPLAY" \
    -c:v libx264rgb -crf 0 -preset ultrafast "$work/bands.mkv" &
rec_pid=$!
sleep 0.6
click 260 48; sleep 0.4                 # split
drag 600 225 600 150                    # drive the upper band
click 187 457; sleep 0.5                # iron for it
click 87 457; sleep 0.4                 # no, a tube
drag 50 540 306 380                     # LFO 1 onto Drive
sleep 0.6; park
wait $rec_pid
ffmpeg -loglevel error -y -i "$work/bands.mkv" \
    -vf "scale=800:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=96:stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=5:diff_mode=rectangle" \
    "$out/bands-and-modulation.gif"
echo "  $out/bands-and-modulation.gif ($(du -h "$out/bands-and-modulation.gif" | cut -f1))"
stop
echo "done"
