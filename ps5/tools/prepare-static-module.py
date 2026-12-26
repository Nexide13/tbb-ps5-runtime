"""Stage the single Broken Bond image for a PS5 module build."""
from pathlib import Path
import argparse
p=argparse.ArgumentParser()
p.add_argument('--generated',required=True,type=Path)
p.add_argument('--output',required=True,type=Path)
a=p.parse_args()
src=a.generated/'default'
dest=a.output/'default'
if not (src/'broken_bond_pch.h').is_file() or not list(src.glob('*.cpp')):
    raise SystemExit('Missing Broken Bond codegen output or unexpected PCH name')
if dest.exists() and any(dest.iterdir()):
    raise SystemExit('Use a clean work directory for each build')
dest.mkdir(parents=True,exist_ok=True)
for path in src.rglob('*'):
    if not path.is_file() or path.suffix not in {'.cpp','.h','.hpp','.inc','.inl','.cmake'}: continue
    target=dest/path.relative_to(src)
    target.parent.mkdir(parents=True,exist_ok=True)
    target.write_text(path.read_text(encoding='utf-8').replace(
        '#if REX_PLATFORM_WIN32 || (REX_PLATFORM_MAC && REX_ARCH_ARM64)',
        '#if REX_PLATFORM_PS5 || REX_PLATFORM_WIN32 || (REX_PLATFORM_MAC && REX_ARCH_ARM64)'),encoding='utf-8')
