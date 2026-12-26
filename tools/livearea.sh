#!/bin/sh
# Regenerate the two packaged LiveArea panels using ImageMagick 7.
set -eu
font=${FONT:-/usr/share/fonts/truetype/artifacts/inter/Inter_700Bold.ttf}
dir=assets/livearea/contents
mkdir -p "$dir"
magick -size 840x500 xc:'#091421' -fill '#122338' -stroke none \
   -draw 'polygon 520,0 840,0 840,500 220,500' \
   -fill '#18334a' -draw 'polygon 745,0 840,0 840,500 445,500' \
   -fill '#64efce' -draw 'rectangle 40,48 46,88' \
   -font "$font" -pointsize 38 -fill '#e5f0ff' -annotate +60+82 'CroPad' \
   -fill '#9ab2cf' -pointsize 15 -annotate +43+117 'BLUETOOTH  HID' \
   -strip -depth 8 -interlace none PNG8:"$dir/bg.png"
magick -size 280x158 xc:'#14273d' -fill '#64efce' -stroke none \
   -draw 'rectangle 0,0 279,5' -font "$font" -gravity center \
   -fill '#e5f0ff' -pointsize 38 -annotate +0-15 'CroPad' \
   -strip -depth 8 -interlace none PNG8:"$dir/startup.png"
