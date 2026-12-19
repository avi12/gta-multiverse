// The plugin's log, multiverse_remix.log beside the game.
#ifndef TOOLS_CLASSICS_PLUGIN_LOG_H_
#define TOOLS_CLASSICS_PLUGIN_LOG_H_

#include <filesystem>
#include <string_view>

namespace classics {

// The folder the game's executable is in.
const std::filesystem::path& GameFolder();

// Appends one line to the log.
void Log(std::string_view message);

}  // namespace classics

#endif  // TOOLS_CLASSICS_PLUGIN_LOG_H_
