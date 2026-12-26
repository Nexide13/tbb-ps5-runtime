#!/usr/bin/env bash
set -euo pipefail
export DEBIAN_FRONTEND=noninteractive
sudo apt-get update -qq
sudo apt-get install -y --no-install-recommends clang-18 llvm-18-dev lld-18 libclang-18-dev libclang-cpp18-dev libclc-18 libclc-18-dev libllvmspirvlib-18-dev spirv-tools spirv-headers glslang-tools libelf-dev libdrm-dev libexpat1-dev libzstd-dev libxml2-dev libwayland-dev pkg-config zlib1g-dev bison flex rsync nasm ninja-build
python3 -m venv "$RUNNER_TEMP/mesa"
source "$RUNNER_TEMP/mesa/bin/activate"
pip install -q meson mako pyyaml packaging ply
export PATH="/usr/lib/llvm-18/bin:$PATH"
export PS5_CLANG="$(command -v clang-18)" CC=clang-18 CXX=clang++-18
export BUILD_JOBS=2 NARUTO_BUILD_JOBS=2
python3 ci/prepare.py
d="$(realpath ../Dusklight-PS5)"
export PS5_PAYLOAD_SDK="$d/.deps/native/ps5-payload-sdk"
python3 "$d/ps5/tools/platform-only.py" --build-radv
v="$d/.deps/src/vulkan"
ln -s "$v" ../PS5_Vulkan
mkdir -p "$HOME/ps5sdk"
ln -s "$v" "$HOME/ps5sdk/native-app-boilerplate"
python3 "$d/ps5/tools/sdl-only.py"
bash ps5/tools/build-ffmpeg.sh
python3 ps5/tools/build-title.py --jobs 2
out=build/release/PPSA99825
mkdir -p "$out/sce_sys" "$out/sce_module"
cp build/native-title/eboot.bin ps5/config/broken_bond.toml "$out/"
cp ps5/sce_sys/param.json "$out/sce_sys/"
cp "$v/runtime/libc.prx" "$out/sce_module/"
(cd "$out" && sha256sum eboot.bin broken_bond.toml sce_sys/param.json sce_module/libc.prx > SHA256SUMS)
