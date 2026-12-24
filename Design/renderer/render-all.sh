#!/bin/bash
# Renders every picture the plugin uses into ../../Assets (about two hours on an M4).
# Usage: ./render-all.sh [path of the compiled studio] [output folder] [amps, for example "7 9 10 12"]
# Pictures that already exist are kept: delete the ones that should be made again.
cd "$(dirname "$0")"
STUDIO=${1:-/tmp/vnd-studio}
A=${2:-../../Assets}; mkdir -p "$A/turn"
AMPS=${3:-5 0 1 2 3 4 6 7 8 9 10 11 12 13 14 15 16}      # 13..16 are the bass amps
ROOMS=" 7 9 10 12 "      # the studio series: a wooden room of its own, so also its own view of the pedals
[ -x "$STUDIO" ] || clang++ -std=c++17 -O2 -fobjc-arc studio.mm -framework Cocoa -framework Metal -framework CoreText -o "$STUDIO" || exit 1
DECK="10 20 30 40 50 60 70 80 90 270 280 290 300 310 320 330 340 350"
main() {
  for v in $AMPS; do
    echo "0 $v 0 0.45 1800 925 240 $A/amp$v.jpg"
    echo "0 $v 0 1.7 1800 925 200 $A/amp${v}hot.jpg"
    echo "0 $v 180 1 1800 925 200 $A/back$v.jpg"
    if [[ "$ROOMS" == *" $v "* ]]; then
      echo "1 $v 0 1 1800 925 200 $A/pedals$v.jpg"
      for a in $DECK; do echo "1 $v $a 1 760 390 110 $A/turn/p${v}_$a.jpg"; done
    elif [ "$v" = 13 ]; then            # the bass amps share one pedal deck of their own
      echo "1 13 0 1 1800 925 240 $A/pedals13.jpg"
      for a in $DECK; do echo "1 13 $a 1 760 390 110 $A/turn/p13_$a.jpg"; done
    elif [ "$v" = 5 ]; then
      echo "1 5 0 1 1800 925 240 $A/pedals.jpg"
      for a in $DECK; do echo "1 5 $a 1 760 390 110 $A/turn/p$a.jpg"; done
    fi
    for a in $(seq 10 10 170) $(seq 190 10 350); do echo "0 $v $a 1 760 390 110 $A/turn/a${v}_$a.jpg"; done
  done | while read -r line; do [ -f "${line##* }" ] || echo "$line"; done | "$STUDIO" studio.metal vandal-logo.png || exit 1

  # The small pictures in the list of amps
  T=$(mktemp -d)
  for v in $AMPS; do
    sips -c 790 1640 "$A/amp$v.jpg" --out "$T/t.jpg" >/dev/null && sips -Z 384 -s formatOptions 85 "$T/t.jpg" --out "$A/thumb$v.jpg" >/dev/null
  done
  rm -r "$T"
}
main
