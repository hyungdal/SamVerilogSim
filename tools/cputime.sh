#!/usr/bin/env bash
# 시뮬레이터로 파일마다 N번(기본 3) 돌려 가장 짧은 사용자 CPU 시간(초)을 찍는다. 벽시계 시간은 이 컨테이너에서 ±20% 흔들린다.
# 사용: [N=5] tools/cputime.sh 시뮬레이터 파일...
b=$1; shift; TIMEFORMAT=%U
for f in "$@"; do
  m=999; for _ in $(seq "${N:-3}"); do t=$( { time $b "$f" > /dev/null 2>&1; } 2>&1 ); m=$(echo "if ($t < $m) $t else $m" | bc); done
  echo "$(basename "$f") $m"
done
