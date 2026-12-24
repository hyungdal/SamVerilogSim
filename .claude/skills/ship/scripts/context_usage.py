#!/usr/bin/env python3
"""현재 Claude Code 세션의 컨텍스트 사용량을 대화 기록 파일에서 읽는다.

마지막 요청의 입력 토큰(캐시 포함)과 출력 토큰을 더한 값이 사용량이다.
창 크기는 기록에 없어서 추정한다: 자동 압축이 일어난 크기, 없으면 200k(이미 넘었으면 1M).
"""
import argparse, glob, json, os, sys

ap = argparse.ArgumentParser()
ap.add_argument("--window", type=int, help="컨텍스트 창 크기(토큰)")
ap.add_argument("--limit", type=float, default=30, help="기준 백분율")
ap.add_argument("--transcript", help="대화 기록 .jsonl 경로")
a = ap.parse_args()

path = a.transcript
if not path:
    root = os.environ.get("CLAUDE_CONFIG_DIR") or os.path.expanduser("~/.claude")
    files = glob.glob(os.path.join(root, "projects", "*", "*.jsonl"))
    sid = os.environ.get("CLAUDE_CODE_SESSION_ID") or os.environ.get("CLAUDE_SESSION_ID")
    files = [f for f in files if sid and sid in os.path.basename(f)] or files
    if not files:
        sys.exit("대화 기록 파일을 찾지 못했습니다")
    path = max(files, key=os.path.getmtime)

used = 0
compact = 0
with open(path, encoding="utf-8") as fh:
    for line in fh:
        try:
            d = json.loads(line)
        except ValueError:
            continue
        if d.get("isSidechain"):
            continue   # 서브에이전트의 사용량은 이 세션의 창과 무관하다
        c = d.get("compactMetadata")
        if c:
            used = c.get("postTokens") or 0
            if c.get("trigger") == "auto":
                compact = max(compact, c.get("preTokens") or 0)
        m = d.get("message")
        u = m.get("usage") if isinstance(m, dict) else None
        if u:
            n = sum(u.get(k) or 0 for k in ("input_tokens", "cache_read_input_tokens", "cache_creation_input_tokens", "output_tokens"))
            used = n or used
if not used:
    sys.exit("기록에 사용량 정보가 없습니다")

if a.window:
    window, why = a.window, "지정한 값"
elif compact:
    window, why = compact, "자동 압축이 일어난 크기"
else:
    window, why = (200_000 if used < 200_000 else 1_000_000), "추정"
pct = 100 * used / window
print(f"사용량 {used:,} / {window:,} 토큰 = {pct:.0f}% (창 크기: {why})")
print(f"기준 {a.limit:g}% " + ("초과: 인계를 진행한다" if pct > a.limit else "이하: 인계하지 않는다"))
