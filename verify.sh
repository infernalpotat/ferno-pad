#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
root=$PWD
mkdir -p build
home=$(mktemp -d "$root/build/home.XXXXXXXX")
trap 'rm -rf -- "$home"' EXIT
export HOME=$home XDG_CONFIG_HOME=$home/config XDG_DATA_HOME=$home/data XDG_STATE_HOME=$home/state XDG_CACHE_HOME=$home/cache XDG_RUNTIME_DIR=$home QT_QPA_PLATFORM=offscreen
unset NOTEPAD_CRASH_FIXTURE
ulimit -c 0
clang-format --dry-run --Werror main.cpp src/*.{cpp,h} tests/*.cpp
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
make -s -C build/app install INSTALL_ROOT="$home/staged"
test -x "$home/staged/usr/bin/linux-notepad"
desktop-file-validate "$home/staged/usr/share/applications/local.notepad.Editor.desktop"
grep -Fxq "Name=FernoPad" "$home/staged/usr/share/applications/local.notepad.Editor.desktop"
grep -Fxq "Icon=local.notepad.Editor" "$home/staged/usr/share/applications/local.notepad.Editor.desktop"
cmp packaging/local.notepad.Editor.png "$home/staged/usr/share/icons/hicolor/512x512/apps/local.notepad.Editor.png"
python3 -IB -m json.tool packaging/local.notepad.Editor.json >/dev/null
python3 -IB tests/check-release.py
python3 -IB tests/check-pages.py
python3 -IB - <<'PY'
from pathlib import Path
from xml.etree import ElementTree
import re
version = re.search(r"^VERSION = (.+)$", Path("notepad.pro").read_text(), re.M)[1]
app = ElementTree.parse("packaging/local.notepad.Editor.metainfo.xml")
assert app.findtext("id") == "local.notepad.Editor"
assert app.find("releases/release").get("version") == version
PY
for script in packaging/*.sh tests/*.sh; do
    bash -n "$script"
done
build test ../../tests/checks.pro
build/test/checks
if [[ ${1:-} == full ]]; then
    build coverage -spec linux-clang ../../tests/checks.pro CONFIG+=coverage CONFIG+=debug
    cd build/coverage
    unset NOTEPAD_TEST_PREVIEWS
    LLVM_PROFILE_FILE=run.profraw ./checks
    llvm-profdata merge -sparse run.profraw -o run.profdata
    llvm-cov report ./checks -instr-profile=run.profdata "$root/src"
    llvm-cov export ./checks -instr-profile=run.profdata -summary-only "$root/src" > coverage.json
    python3 -IB - <<'PY'
import json,pathlib
results=json.loads(pathlib.Path("coverage.json").read_text())["data"][0]["files"]
summaries={pathlib.Path(item["filename"]).name:item["summary"] for item in results}
for name in ["format.cpp","storage.cpp","session.cpp","page.cpp"]:
    for metric,threshold in [("lines",95),("branches",90)]:
        result=summaries[name][metric]["percent"]
        if result < threshold:
            raise SystemExit(f"{name} {metric} at {result:.2f}% below {threshold}%")
PY
fi
