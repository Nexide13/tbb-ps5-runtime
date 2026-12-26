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
# The ABI hashes raw bytes. Match the 43 CRLF headers from the Windows SDK.
for name in [
  "include/rex/chrono/chrono.h",
  "include/rex/platform.h",
  "include/rex/platform/dynlib.h",
  "include/rex/string/numeric.h",
  "include/rex/system/xmemory.h",
  "include/rex/thread/fiber.h",
  "thirdparty/fmt/include/fmt/base.h",
  "thirdparty/fmt/include/fmt/format.h",
  "thirdparty/simde/simde/check.h",
  "thirdparty/simde/simde/debug-trap.h",
  "thirdparty/simde/simde/hedley.h",
  "thirdparty/simde/simde/simde-align.h",
  "thirdparty/simde/simde/simde-arch.h",
  "thirdparty/simde/simde/simde-common.h",
  "thirdparty/simde/simde/simde-constify.h",
  "thirdparty/simde/simde/simde-detect-clang.h",
  "thirdparty/simde/simde/simde-diagnostic.h",
  "thirdparty/simde/simde/simde-f16.h",
  "thirdparty/simde/simde/simde-features.h",
  "thirdparty/simde/simde/simde-math.h",
  "thirdparty/simde/simde/x86/avx.h",
  "thirdparty/simde/simde/x86/avx2.h",
  "thirdparty/simde/simde/x86/mmx.h",
  "thirdparty/simde/simde/x86/sse.h",
  "thirdparty/simde/simde/x86/sse2.h",
  "thirdparty/simde/simde/x86/sse3.h",
  "thirdparty/simde/simde/x86/sse4.1.h",
  "thirdparty/simde/simde/x86/sse4.2.h",
  "thirdparty/simde/simde/x86/ssse3.h",
  "thirdparty/spdlog/include/spdlog/common.h",
  "thirdparty/spdlog/include/spdlog/details/backtracer.h",
  "thirdparty/spdlog/include/spdlog/details/circular_q.h",
  "thirdparty/spdlog/include/spdlog/details/log_msg.h",
  "thirdparty/spdlog/include/spdlog/details/log_msg_buffer.h",
  "thirdparty/spdlog/include/spdlog/details/null_mutex.h",
  "thirdparty/spdlog/include/spdlog/details/periodic_worker.h",
  "thirdparty/spdlog/include/spdlog/details/registry.h",
  "thirdparty/spdlog/include/spdlog/details/synchronous_factory.h",
  "thirdparty/spdlog/include/spdlog/fmt/fmt.h",
  "thirdparty/spdlog/include/spdlog/logger.h",
  "thirdparty/spdlog/include/spdlog/spdlog.h",
  "thirdparty/spdlog/include/spdlog/tweakme.h",
  "thirdparty/spdlog/include/spdlog/version.h"
]:
    header=sdk/name
    header.write_bytes(header.read_bytes().replace(b'\r\n',b'\n').replace(b'\n',b'\r\n'))
run(sys.executable,'ps5/tools/module-support.py','--output','build/check')
if 'ddff7613039a2b88dafd88f3b5f39f9a917026f9ee32216b0fdaf52d30fd5ce0' not in Path('build/check/module_abi.h').read_text():
    sys.exit('ABI mismatch: check SDK headers and line endings')
