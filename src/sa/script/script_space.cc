// Finds the script space in use, stock or moved by a limit adjuster.

#include "sa/script/script_space.h"

#include "core/memory/memory.h"
#include "sa/addresses.h"

namespace multiverse::sa {
namespace {

constexpr std::uint8_t kAddEaxImm32 = 0x05;

}  // namespace

std::uint8_t* ScriptSpace() {
  const auto* instruction = core::FromAddress<const std::uint8_t*>(
      address::kScriptSpaceAddInstruction);
  const core::Address base = instruction[0] == kAddEaxImm32
                                 ? *core::FromAddress<const core::Address*>(
                                       core::AddressOf(instruction + 1))
                                 : address::kScriptSpace;
  return core::FromAddress<std::uint8_t*>(base);
}

int& ScriptGlobalInt(std::size_t offset) {
  return *core::FromAddress<int*>(core::AddressOf(ScriptSpace()) + offset);
}

float& ScriptGlobalFloat(std::size_t offset) {
  return *core::FromAddress<float*>(core::AddressOf(ScriptSpace()) + offset);
}

}  // namespace multiverse::sa
