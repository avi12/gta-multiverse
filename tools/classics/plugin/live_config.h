// Applies edits of the game's rtx.conf to the running renderer.
#ifndef TOOLS_CLASSICS_PLUGIN_LIVE_CONFIG_H_
#define TOOLS_CLASSICS_PLUGIN_LIVE_CONFIG_H_

namespace classics {

// Watches the game folder for as long as the process lives. Never returns.
void WatchConfig();

}  // namespace classics

#endif  // TOOLS_CLASSICS_PLUGIN_LIVE_CONFIG_H_
