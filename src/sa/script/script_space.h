// Access to the SCM script space (main.scm and its global variables),
// wherever a limit adjuster has moved it.

#ifndef GTA_MULTIVERSE_SRC_SA_SCRIPT_SCRIPT_SPACE_H_
#define GTA_MULTIVERSE_SRC_SA_SCRIPT_SCRIPT_SPACE_H_

#include <cstddef>
#include <cstdint>

namespace multiverse::sa {

// Start of the script space currently used by the engine.
std::uint8_t* ScriptSpace();

// Global variable at byte `offset` into the script space.
int& ScriptGlobalInt(std::size_t offset);
float& ScriptGlobalFloat(std::size_t offset);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_SCRIPT_SCRIPT_SPACE_H_
