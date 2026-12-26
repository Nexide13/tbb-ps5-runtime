#include "game_module.h"

#include <cstring>
#include <stdexcept>

#include "loader.h"
#include "module_abi.h"  // generated: BROKEN_BOND_MODULE_ABI

// Generated from ps5/module/host-imports.txt: the runtime symbols the module
// imports, by name.
void* broken_bond_host_symbol(const char* name);

namespace broken_bond_module {
namespace {
game_module::Image g_image;
const rex::PPCImageInfo* g_main_image = nullptr;

void* Required(const char* name, size_t size = 1) {
  void* result = g_image.symbol(name, size);
  if (!result) throw std::runtime_error(std::string("Missing game module symbol: ") + name);
  return result;
}
}  // namespace

bool Load(const char* path, std::string& error) {
  if (g_main_image) return true;
  if (!g_image.load(path, broken_bond_host_symbol, error)) return false;
  try {
    if (std::memcmp(Required("broken_bond_module_abi", sizeof(BROKEN_BOND_MODULE_ABI)), BROKEN_BOND_MODULE_ABI,
                    sizeof(BROKEN_BOND_MODULE_ABI))) {
      throw std::runtime_error(
          "Game module was built for a different app version; rerun setup from the matching "
          "release");
    }
    auto* image = static_cast<const rex::PPCImageInfo*>(
        Required("PPCImageConfig", sizeof(rex::PPCImageInfo)));
    g_main_image = image;
    return true;
  } catch (const std::exception& ex) {
    error = ex.what();
    return false;
  }
}

const rex::PPCImageInfo& MainImage() { return *g_main_image; }
}  // namespace broken_bond_module
