// Copyright 2026 gta-multiverse authors.
//
// Entry points that skel/win/win.cpp provides in guest mode. They replay
// WinMain's start-up and frame code without a window or message pump.

#ifndef GTA_MULTIVERSE_ENGINES_GUEST_GUEST_BOOT_H_
#define GTA_MULTIVERSE_ENGINES_GUEST_GUEST_BOOT_H_

#ifdef MULTIVERSE_GUEST

// Starts RenderWare on the host device and loads the world, ready to step.
RwBool MultiverseGuestBoot(HWND window, HINSTANCE instance, RwUInt32 width,
                           RwUInt32 height);

// Runs one game frame: process, render, and (suppressed) present.
void MultiverseGuestFrame(void);

// Unloads the world and RenderWare so MultiverseGuestBoot can run again.
void MultiverseGuestShutdown(void);

#endif  // MULTIVERSE_GUEST

#endif  // GTA_MULTIVERSE_ENGINES_GUEST_GUEST_BOOT_H_
