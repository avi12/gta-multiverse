// Keeps the game's camera sized when its window reports no size.

#ifndef GTA_MULTIVERSE_SRC_SA_WINDOW_CAMERA_SIZE_H_
#define GTA_MULTIVERSE_SRC_SA_WINDOW_CAMERA_SIZE_H_

namespace multiverse::sa {

// Under RTX Remix the camera's picture reads as 0 x 0 and its projection
// turns into not-a-numbers; such frames are sized `width` x `height` instead.
void KeepCameraSized(int width, int height);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_WINDOW_CAMERA_SIZE_H_
