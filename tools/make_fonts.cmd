@echo off
rem Regenerates the Pixelify Sans fonts for LVGL (needs Node.js and the network the first time).
rem Usage: tools\make_fonts.cmd  (from the project folder)
for %%s in (16 24 32 48) do (
    call npx -y lv_font_conv@1.5.3 --font art\fonts\PixelifySans.ttf -r 0x20-0x7E --size %%s --bpp 1 --format lvgl --lv-include lvgl.h --lv-font-name pixelify_%%s --no-compress -o app\ui\fonts\pixelify_%%s.c
)
