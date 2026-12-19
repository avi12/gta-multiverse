// The one call this plugin makes into Remix's bridge API: setting an option of
// the running renderer. The ABI is that of the Remix 1.6.1 x86 bridge client.
#ifndef TOOLS_CLASSICS_PLUGIN_REMIX_API_H_
#define TOOLS_CLASSICS_PLUGIN_REMIX_API_H_

#include <string>

namespace classics {

// Sets one rtx.conf option in the running game. False, with the reason logged,
// when the bridge API cannot be reached or refuses the value.
bool SetRemixOption(const std::string& key, const std::string& value);

}  // namespace classics

#endif  // TOOLS_CLASSICS_PLUGIN_REMIX_API_H_
