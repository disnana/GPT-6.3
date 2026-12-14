#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
src=${1:-flight.avi}
duration=$(ffprobe -v error -show_entries format=duration -of csv=p=0 "$src")
read -r card fade audio < <(awk -v t="$duration" 'BEGIN {if (t>2.5) print t-2.08, t-0.54, t-1.65}')
video="fade=in:d=0.4"
video+=",drawbox=x=0:y=0:w=iw:h=ih:color=0x050a19@0.71:t=fill:enable='gte(t,$card)'"
video+=",drawtext=font='DejaVu Sans':text='S T A R F A L L':fontcolor=0xe9faff:fontsize=h*0.115:x=(w-text_w)/2:y=h*0.39:enable='gte(t,$card)'"
video+=",drawtext=font='DejaVu Sans':text='A R M A D A':fontcolor=0x75f5ec:fontsize=h*0.04:x=(w-text_w)/2:y=h*0.56:enable='gte(t,$card)'"
video+=",fade=out:st=$fade:d=0.5"
ffmpeg -loglevel error -y -i "$src" -vf "$video" -af "afade=in:d=0.2,afade=out:st=$audio:d=1.6" \
    -c:v libx264 -preset veryfast -crf 17 -pix_fmt yuv420p -c:a aac -b:a 192k \
    -movflags +faststart "${2:-Starfall.mp4}"
