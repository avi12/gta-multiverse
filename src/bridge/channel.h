// The lock-free exchange over one Channel: a seqlock for the pose and a triple
// buffer for pictures. One writer and one reader per channel; neither blocks.
#ifndef BRIDGE_CHANNEL_H_
#define BRIDGE_CHANNEL_H_

#include <cstdint>
#include <optional>

#include "bridge/protocol.h"

namespace bridge {

void WritePose(Channel& channel, const Pose& pose);

// Nothing before the first pose, or if the writer kept interrupting.
std::optional<Pose> ReadPose(const Channel& channel);

// A slot the reader is not using and that is not the latest picture.
std::uint32_t BeginPicture(const Channel& channel);

// Makes a filled slot, whose PictureInfo is set, the latest picture.
void PublishPicture(Channel& channel, std::uint32_t slot);

// Takes the latest picture's slot, which stays unwritten until ReleasePicture.
std::optional<std::uint32_t> AcquirePicture(Channel& channel);

void ReleasePicture(Channel& channel);

}  // namespace bridge

#endif  // BRIDGE_CHANNEL_H_
