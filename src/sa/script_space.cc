#include "sa/script_space.h"

#include "sa/addresses.h"

namespace multiverse::sa {
namespace {

constexpr std::uint8_t kAddEaxImm32 = 0x05;

}  // namespace

std::uint8_t* ScriptSpace() {
  const auto* instruction = reinterpret_cast<const std::uint8_t*>(
      address::kScriptSpaceAddInstruction);
  const core::Address base =
      instruction[0] == kAddEaxImm32
          ? *reinterpret_cast<const core::Address*>(instruction + 1)
          : address::kScriptSpace;
  return reinterpret_cast<std::uint8_t*>(base);
}

int& ScriptGlobalInt(std::size_t offset) {
  return *reinterpret_cast<int*>(ScriptSpace() + offset);
}

float& ScriptGlobalFloat(std::size_t offset) {
  return *reinterpret_cast<float*>(ScriptSpace() + offset);
}

}  // namespace multiverse::sa
