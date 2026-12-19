#!/bin/bash
# estudio.sh in.png out.jpg : pone un render con fondo transparente sobre un fondo de estudio gris (degradado radial)
w=$(identify -format %w "$1"); h=$(identify -format %h "$1")
convert -size ${w}x${h} radial-gradient:'#F1F2F4'-'#B9BEC7' "$1" -compose over -composite -quality 90 "$2"
