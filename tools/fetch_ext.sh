#!/usr/bin/env bash
# 외부 채점용 테스트를 ext/ 에 받는다(저장소에는 포함하지 않음).
set -e
cd "$(dirname "$0")/.."; mkdir -p ext; cd ext
get() { [[ -e $2 ]] || git clone -q --depth 1 "$1" "$2"; }
get https://github.com/steveicarus/iverilog.git iverilog
get https://github.com/chipsalliance/sv-tests.git sv-tests
get https://github.com/accellera-official/uvm-core.git uvm-core
get https://github.com/YosysHQ/picorv32.git picorv32
get https://github.com/verilator/verilator.git verilator
ls
