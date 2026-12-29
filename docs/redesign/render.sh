#!/bin/bash
# Renders each mockup in mockups.html to png/*.jpg with the Chrome flatpak (headless).
cd "$(dirname "$(readlink -f "$0")")" || exit 1
for s in ${@:-A1 A2 B1 C1 A8 B8 C8}; do
  flatpak run --filesystem="$PWD" com.google.Chrome --headless=new --disable-gpu --hide-scrollbars \
    --user-data-dir=/tmp/mockup-chrome --allow-file-access-from-files --window-size=1920,1080 \
    --screenshot="$PWD/png/$s.png" "file://$PWD/mockups.html?s=$s" 2>/dev/null
  magick "png/$s.png" -quality 90 "png/$s.jpg" && rm "png/$s.png"
done
