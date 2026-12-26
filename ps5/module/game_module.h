// The game code lives in a private module that setup builds from the player's
// own disc; the app (eboot.bin) contains only the runtime.
#pragma once

#include <string>

#include <rex/image_info.h>

namespace broken_bond_module {
inline constexpr char kPath[] = "/app0/game/broken_bond.module";

// Loads and binds the module once. On failure, error describes the problem.
bool Load(const char* path, std::string& error);

// Valid after Load succeeded.
const rex::PPCImageInfo& MainImage();
}  // namespace broken_bond_module
