#!/bin/zsh
# Draws the app icon of both apps from the SVG files here. Run it on a Mac after changing one; it
# needs Google Chrome and ImageMagick. The builds use the files it writes, so git keeps those too.
set -euo pipefail
cd "${0:a:h}/.."
chrome="/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
work=$PWD/build/icon
mkdir -p $work/mac.iconset $work/windows

# draw <svg> <pixels> <png> [part of the svg to show]
draw() {
  # Drawn four times too large, then shrunk: that removes the noise Chrome adds to gradients, which
  # would double the size of the files.
  local side=$(($2 * 4))
  # Chrome's page can be larger than its window, so the image gets its size here.
  print "<body style='margin:0'><img style='display:block' width=$side height=$side" \
    "src='$PWD/icon/$1.svg${4:+#svgView(viewBox($4))}'>" >$work/page.html
  "$chrome" --headless=new --disable-gpu --hide-scrollbars --force-color-profile=srgb \
    --user-data-dir=$work/chrome --default-background-color=00000000 --window-size=$side,$side \
    --screenshot=$work/page.png file://$work/page.html 2>/dev/null
  magick $work/page.png -scale 25% -depth 8 -strip $3
}

for size drawing in 16 small 32 small 128 large 256 large 512 large; do
  draw $drawing $size $work/mac.iconset/icon_${size}x$size.png
  draw $drawing $((size * 2)) $work/mac.iconset/icon_${size}x$size@2x.png
done
iconutil --convert icns --output macos/AppIcon.icns $work/mac.iconset

# A Windows icon has no margin around it. The settings window takes its 32 and 128 for the title bar
# and the taskbar.
for size in 16 20 24 32; do draw windows-$size $size $work/windows/$size.png; done
for size in 40 48 64 128 256; do draw large $size $work/windows/$size.png 100,100,824,824; done
magick $work/windows/{16,20,24,32,40,48,64,128,256}.png -type TrueColorAlpha \
  -define icon:png-compression-size=256 windows/src/vkey.ico
