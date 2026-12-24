#!/usr/bin/env bash
# 기본 브랜치와 현재 브랜치를 뺀 브랜치를 "삭제 가능"과 "확인 필요"로 나눠 보여 준다. 지우지는 않는다.
# 비교 대상은 원격에 올라간 기본 브랜치와 현재 브랜치다. 로컬에만 있는 커밋은 안전하다고 보지 않는다.
set -euo pipefail
# 클라우드 세션의 클론은 기본 브랜치만 추적하기도 해서 모든 브랜치를 명시해 받는다
git fetch -q --prune origin '+refs/heads/*:refs/remotes/origin/*'
def=$(git symbolic-ref -q --short refs/remotes/origin/HEAD || true); def=${def#origin/}
if [[ -z $def ]]; then def=$(git ls-remote --symref origin HEAD | sed -n 's|^ref: refs/heads/\([^[:space:]]*\).*|\1|p'); fi
[[ -n $def ]] || { echo "기본 브랜치를 알 수 없습니다"; exit 1; }
cur=$(git branch --show-current)
keep=("refs/remotes/origin/$def")
if [[ -n $cur ]] && git show-ref -q --verify "refs/remotes/origin/$cur"; then keep+=("refs/remotes/origin/$cur"); fi
echo "기본 브랜치: $def, 현재 브랜치: ${cur:-없음}"
found=0
while read -r ref; do
  case $ref in refs/remotes/origin/*) where=원격; name=${ref#refs/remotes/origin/} ;; *) where=로컬; name=${ref#refs/heads/} ;; esac
  [[ $name == HEAD || $name == "$def" || $name == "$cur" ]] && continue
  found=1; best=-1
  for k in "${keep[@]}"; do n=$(git rev-list --count "$k..$ref"); if ((best < 0 || n < best)); then best=$n; fi; done
  info=$(git log -1 --format='%cs %an' "$ref")
  if ((best == 0)); then echo "삭제 가능  $where $name  (마지막 커밋 $info)"; else echo "확인 필요  $where $name  다른 곳에 없는 커밋 ${best}개 (마지막 커밋 $info)"; fi
done < <(git for-each-ref --format='%(refname)' refs/remotes/origin refs/heads)
if ((!found)); then echo "정리할 브랜치가 없습니다"; fi
