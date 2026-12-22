#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
root=$PWD
mkdir -p build
home=$(mktemp -d "$root/build/home.XXXXXXXX")
trap 'rm -rf -- "$home"' EXIT
export HOME=$home XDG_CONFIG_HOME=$home/config XDG_DATA_HOME=$home/data XDG_STATE_HOME=$home/state XDG_CACHE_HOME=$home/cache XDG_RUNTIME_DIR=$home QT_QPA_PLATFORM=offscreen
ulimit -c 0
clang-format --dry-run --Werror src/*.{cpp,h} tests/*.cpp
python3 -IB - <<'PY'
import pathlib,re
for path in pathlib.Path().glob('**/*.md'):
    if 'build' in path.parts: continue
    for link in re.findall(r'\]\(([^)]+)\)',path.read_text()):
        if '://' not in link: assert (path.parent/link.split('#')[0]).exists(),link
for folder,limit in [('src',600),('tests',1200)]:
    for path in pathlib.Path(folder).glob('*'):
        if path.suffix not in ('.cpp','.h'): continue
        code=path.read_text()
        assert sum(bool(line.strip()) and not line.strip().startswith('//') for line in code.splitlines()) < limit, path
        if path.stem in ('storage','format','session'): assert 'QWidget' not in code
PY
build() (
    mkdir -p "build/$1"
    cd "build/$1"
    shift
    qmake6 "$@"
    make -sj8
)
build app ../../notepad.pro
build test ../../tests/checks.pro
build/test/checks
if [[ ${1:-} == full ]]; then
    build coverage -spec linux-clang ../../tests/checks.pro CONFIG+=coverage CONFIG+=debug
    cd build/coverage
    LLVM_PROFILE_FILE=run.profraw ./checks
    llvm-profdata merge -sparse run.profraw -o run.profdata
    llvm-cov report ./checks -instr-profile=run.profdata "$root/src"
fi
