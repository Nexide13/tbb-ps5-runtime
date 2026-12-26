import hashlib,json,subprocess,sys
from pathlib import Path
def run(*a): subprocess.run(a,check=True)
def checkout(path,repo,rev):
    run('git','init','-q',path)
    run('git','-C',path,'remote','add','origin','https://github.com/'+repo+'.git')
    run('git','-C',path,'fetch','-q','--depth=1','origin',rev)
    run('git','-C',path,'checkout','-q','--detach',rev)
d=Path('../Dusklight-PS5').resolve()
checkout(d,'mshivam019/dusklight-ps5','bc891641fe11bb897524af9c6c65f22551bd6fdf')
tools=d/'ps5/tools'
# Use only the platform and SDL portions of the pinned bootstrap.
setup=(tools/'setup-deps.py').read_text()
setup=setup.replace("('dawn', 'dawn'), ","").replace("('abseil2024', 'abseil-20240722'),","")
setup=setup[:setup.index('    # Private Aurora')]+setup[setup.index('    if args.sources_only:'):]
(tools/'platform-only.py').write_text(setup)
sdl=(tools/'build.py').read_text()
sdl=sdl[:sdl.index('    for name, folder')]+sdl[sdl.index('    sdl = ROOT'):sdl.index('    dawn = ROOT')]+"\nmain()\n"
(tools/'sdl-only.py').write_text(sdl)
src=Path('upstream/naruto-rise-recomp')
pins=json.load(open('sdk-pins.json'))
checkout(src,'jorjbarbosa/naruto-rise-recomp',pins['naruto'])
sdk=src/'sdk'
checkout(sdk,'rexglue/rexglue-sdk',pins['sdk'])
run('git','-C',sdk,'submodule','update','--init','--depth','1','--jobs','4')
for name,h in sorted(pins['patches'].items()):
    p=src/'patches/sdk'/name
    if hashlib.sha256(p.read_bytes()).hexdigest()!=h: sys.exit('Patch mismatch: '+name)
    run('git','-C',sdk,'apply',p.resolve())
run('git','-C',sdk,'apply',Path('ps5/patches/rexglue-ps5.patch').resolve())
run(sys.executable,'ps5/tools/module-support.py','--output','build/check')
if 'ddff7613039a2b88dafd88f3b5f39f9a917026f9ee32216b0fdaf52d30fd5ce0' not in Path('build/check/module_abi.h').read_text():
    sys.exit('ABI mismatch: check SDK headers and line endings')
