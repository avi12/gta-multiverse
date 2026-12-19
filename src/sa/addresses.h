// Single source of truth for every GTA San Andreas 1.0 US (HOODLUM
// 14,383,616-byte gta_sa.exe) address multiverse touches.
//
// Sources: "sdk" = Dryxio/plugin-sdk-sa (plugin_sa/game_sa/*.cpp);
// "disasm" = read from the 1.0 US executable with capstone; "scm" =
// offsets inside the stock data/script/main.scm.

#ifndef GTA_MULTIVERSE_SRC_SA_ADDRESSES_H_
#define GTA_MULTIVERSE_SRC_SA_ADDRESSES_H_

#include <array>
#include <cstdint>

#include "core/memory/patch.h"

namespace multiverse::sa::address {

using core::Address;

// --- Game state machine (WinMain's Idle loop) ---------------------------

// int gGameState (sdk CGame.cpp). States 1-4 play the logo and intro
// movies, 5 initialises once, 6 sets up the front end, 7 shows the menu,
// 8 starts the game, 9 is in-game.
inline constexpr Address kGameState = 0xC8D4C0;
// Jump table of the `switch (gGameState)` at 0x748AA1 (disasm), one
// 32-bit entry per state.
inline constexpr Address kGameStateJumpTable = 0x748EF8;
// Case 5, GS_INIT_ONCE (disasm): loads the game data, then goes to 6.
inline constexpr Address kGameStateInitOnceCase = 0x748C0D;
// Case 6, GS_INIT_FRONTEND: `mov byte [FrontEndMenuManager +
// m_bStartUpFrontEndRequested], 1` (disasm; field offset 0x33 from sdk).
inline constexpr Address kRequestStartUpFrontEnd = 0x748C6B;

// --- Device and video mode selection (psSelectDevice) -------------------

// `jle` taken when only one render adapter exists (disasm).
inline constexpr Address kSingleAdapterBranch = 0x746225;
// `jne` that skips the "Device Selection" dialog box (disasm).
inline constexpr Address kDeviceDialogBranch = 0x746234;
// int: video mode used when the dialog is skipped; -1 until chosen
// (disasm, read at 0x746265).
inline constexpr Address kSelectedVideoMode = 0x8D6220;

// WndProc, when the window loses focus: `call 0x53BC60`, which requests the
// pause menu (disasm).
inline constexpr Address kPauseMenuOnFocusLossCall = 0x748063;

// bool IsForegroundApp(): reads ForegroundApp (0x8D621C); CPad only reads
// input while it is true (disasm).
inline constexpr Address kIsForegroundApp = 0x746060;
inline constexpr Address kForegroundApp = 0x8D621C;

// char** GetVideoModeList() (0x745AF0, disasm): one name per RenderWare
// video mode, null for modes the menu hides (such as the windowed mode).
// Called by the Display Setup menu when drawing (0x57A05A) and when
// changing (0x57CFA7) the resolution.
inline constexpr Address kMenuDrawVideoModeListCall = 0x57A05A;
inline constexpr Address kMenuChangeVideoModeListCall = 0x57CFA7;
// CMenuManager FrontEndMenuManager and the fields the test harness uses to
// open a menu page (sdk CMenuManager.h offsets): m_bStartUpFrontEndRequested
// (+0x33), m_bMenuActive (+0x5C); char SwitchToNewScreen(char page).
inline constexpr Address kFrontEndMenuManager = 0xBA6748;
inline constexpr Address kMenuStartUpRequested = 0xBA677B;
inline constexpr Address kMenuActive = 0xBA67A4;
inline constexpr Address kMenuSwitchToNewScreen = 0x573680;
// int RwEngineGetNumVideoModes() (disasm, sizes the list at 0x745B1E).
inline constexpr Address kRwEngineGetVideoModeCount = 0x7F2CC0;

// The calls to CameraSize(camera, rect, view window, aspect) (0x72FC70,
// disasm) with no rect, which then measures the camera's picture.
inline constexpr std::array<Address, 5> kCameraSizeCalls = {
    0x53D708, 0x53D7D3, 0x53E7E4, 0x53EB44, 0x53EC61};

// RsGlobal.width / .height: the size the game renders at. Fullscreen modes
// set them from the video mode (0x74633B, disasm); the windowed mode keeps
// the 640x480 start-up value.
inline constexpr Address kRsGlobalWidth = 0xC17044;
inline constexpr Address kRsGlobalHeight = 0xC17048;
// RsGlobal.maxFPS: the frame limiter's cap, set to 30 in RsInitialise
// (0x619620, disasm; field from sdk skeleton.h).
inline constexpr Address kRsGlobalMaxFps = 0xC1704C;
// The main loop limits frames only while the menu's Frame Limiter is on:
// `cmp [m_bPrefsFrameLimiter 0xBA6794], bl; jne limit` (disasm), followed
// by the limiter at 0x748D81.
inline constexpr Address kFrameLimiterCheck = 0x748D62;

// Import address table slots of the game's window calls (pefile).
inline constexpr Address kImportSetWindowPos = 0x8582E0;
inline constexpr Address kImportShowWindow = 0x858278;
inline constexpr Address kImportSetForegroundWindow = 0x8582B8;
inline constexpr Address kImportSetFocus = 0x8582D8;
inline constexpr Address kImportSetCursorPos = 0x858300;
inline constexpr Address kImportClipCursor = 0x858294;

// --- User files folder -------------------------------------------------

// char* GetUserFilesFolder(): fills and returns kUserFilesFolder with
// "<Documents>\GTA San Andreas User Files" (disasm).
inline constexpr Address kGetUserFilesFolder = 0x744FB0;
inline constexpr Address kUserFilesFolder = 0xC92368;
// Every `call GetUserFilesFolder` (disasm). Other plugins (SilentPatch)
// retarget these, bypassing a hook on the function itself. The first one
// (0x747470, psInitialise) runs before plugins load with the dinput8 loader.
inline constexpr Address kGetUserFilesFolderCalls[] = {0x538860, 0x619075,
                                                       0x747470};

// --- Plugin start-up ------------------------------------------------------

// When the ASI loader is the vorbisFile.dll proxy (a static import), every
// plugin loads before the entry point and the CRT start-up's `call WinMain`
// (0x748710; disasm) is the first point after all of them. As dinput8.dll
// it loads only when the game opens DirectInput, after the window exists
// and after WinMain's start-up code, so that call never comes.
inline constexpr Address kWinMainCall = 0x8246EC;
// The first `call` in psSelectDevice (0x746190), to RwEngineGetNumSubSystems
// (disasm): the window exists and the video mode is not chosen yet. Reached
// with either loader.
inline constexpr Address kSelectDeviceStartCall = 0x7461AA;

// --- Script engine ------------------------------------------------------

// char CTheScripts::ScriptSpace[]: main.scm is loaded here, so global
// variable $N lives at ScriptSpace + 4 * N (sdk). Limit adjusters move it,
// so read its address from code that uses it: the imm32 of
// `add eax, ScriptSpace` at 0x463DAD (disasm).
inline constexpr Address kScriptSpace = 0xA49960;
inline constexpr Address kScriptSpaceAddInstruction = 0x463DAD;
// CRunningScript* CTheScripts::pActiveScripts, the running SCM threads
// (sdk).
inline constexpr Address kActiveScripts = 0xA8B42C;
// `call CTheScripts::StartNewScript(ip)` inside the START_MISSION (0417)
// opcode handler (disasm; callee 0x464C20 from sdk).
inline constexpr Address kStartMissionNewScriptCall = 0x489A7A;

// --- Frame loop, rendering and audio -------------------------------------

// WinMain's `call IsAlreadyRunning` (0x7468E0), which makes a second copy of
// the game quit at once (disasm).
inline constexpr Address kAlreadyRunningCall = 0x74872D;

// `call CGame::Process` in Idle, once per frame (disasm; callee 0x53BEE0
// from sdk).
inline constexpr Address kGameProcessCall = 0x53E981;
// `call RenderScene` (0x53DF40, sdk) in Idle: the world, without effects or
// the HUD (disasm).
inline constexpr Address kRenderSceneCall = 0x53EABF;
// `call RenderEffects` (0x53E170, sdk) in Idle: coronas, the sun's glare and
// particles over the drawn world, before the HUD (disasm).
inline constexpr Address kRenderEffectsCall = 0x53EAD3;
// `call Render2dStuff` (0x53E230, sdk) in Idle: the HUD (disasm).
inline constexpr Address kRender2dStuffCall = 0x53EB12;
// CPad::NewMouseControllerState (sdk), and the preferences CPad::UpdateMouse
// (0x53F3C0, disasm) negates its axes by: unless kMouseAxesAsRead is set, a
// nonzero kMouseNegateX / kMouseNegateY flips that axis.
inline constexpr Address kNewMouseState = 0xB73418;
inline constexpr Address kMouseAxesAsRead = 0xBA67A4;
inline constexpr Address kMouseNegateX = 0xBA6744;
inline constexpr Address kMouseNegateY = 0xBA6745;
// CPad::Pads[0] (0xB73458) .DisablePlayerControls (offset 0x10E, sdk).
inline constexpr Address kDisablePlayerControls = 0xB73458 + 0x10E;
// IsAlreadyRunning (0x7468E0, disasm): where the game's mutex exists but its
// window does not, it reads a null window handle and crashes. From here, a
// jump reaches the `return false` at 0x746938.
inline constexpr Address kRunningWithoutWindow = 0x746924;
// IDirect3DDevice9* RwD3D9Device (sdk common.cpp).
inline constexpr Address kD3D9Device = 0xC97C28;
// CAudioEngine AudioEngine, SetEffectsMasterVolume(char) and
// SetMusicMasterVolume(char) (sdk CAudioEngine.cpp).
inline constexpr Address kAudioEngine = 0xB6BC90;
inline constexpr Address kSetEffectsMasterVolume = 0x506E10;
inline constexpr Address kSetMusicMasterVolume = 0x506DE0;

// unsigned char CClock::ms_nGameClockHours / ms_nGameClockMinutes (sdk).
inline constexpr Address kClockHours = 0xB70153;
inline constexpr Address kClockMinutes = 0xB70152;

// --- Sky and lights (for the Remix bridge) -------------------------------

// CVector CTimeCycle::m_VectorToSun[16], towards the sun, indexed by
// int CTimeCycle::m_CurrentStoredValue (sdk CTimeCycle.cpp).
inline constexpr Address kVectorToSun = 0xB7CA50;
inline constexpr Address kTimeCycleStoredValue = 0xB79FD0;
// CColourSet CTimeCycle::m_CurrentColours (sdk CTimeCycle.cpp).
inline constexpr Address kCurrentColours = 0xB7C4A0;
// float CWeather::Foggyness / CloudCoverage (sdk CWeather.cpp).
inline constexpr Address kWeatherFoggyness = 0xC81300;
inline constexpr Address kWeatherCloudCoverage = 0xC81304;
// CRegisteredCorona CCoronas::aCoronas[64] (sdk CCoronas.cpp).
inline constexpr Address kCoronas = 0xC3E058;
inline constexpr int kCoronaCount = 64;

// --- Player and camera --------------------------------------------------

// CPlayerPed* FindPlayerPed(int player = -1) (sdk common.cpp).
inline constexpr Address kFindPlayerPed = 0x56E210;
// CVector* FindPlayerCoors(CVector* out, int player = -1) (sdk common.cpp).
inline constexpr Address kFindPlayerCoors = 0x56E010;
// CEntity virtual table slot of Teleport(CVector, bool) (sdk CEntity.cpp).
inline constexpr int kEntityTeleportVtableSlot = 14;
// void CPlaceable::SetHeading(float radians) (sdk CPlaceable.cpp) and
// CPed::m_fHeadingCurrent / m_fHeadingGoal (sdk CPed.h offsets).
inline constexpr Address kPlaceableSetHeading = 0x43E0C0;
inline constexpr int kPedHeadingCurrentOffset = 0x558;
inline constexpr int kPedHeadingGoalOffset = 0x55C;
// CPed::m_pPlayerData and CPlayerData::m_fMoveBlendRatio (sdk): 0 standing,
// 1 walking, 2 running.
inline constexpr int kPedPlayerDataOffset = 0x480;
inline constexpr int kPlayerDataMoveBlendOffset = 0x14;
// float CWorld::FindGroundZFor3DCoord(x, y, z, bool* found, CEntity**)
// (sdk CWorld.cpp).
inline constexpr Address kFindGroundZFor3DCoord = 0x5696C0;
// void CCamera::SetCameraDirectlyBehindForFollowPed_CamOnAString() (sdk).
inline constexpr Address kCameraBehindPlayer = 0x50BD40;
// CCamera TheCamera and CCamera::Fade(float seconds, short direction)
// (sdk CCamera.cpp).
inline constexpr Address kTheCamera = 0xB6F028;
inline constexpr Address kCameraFade = 0x50AC20;
// CCamera::SetCamPositionForFixedMode(source, up offset),
// TakeControlNoEntity(target, switch type, controller) and
// RestoreWithJumpCut() (sdk CCamera.cpp).
inline constexpr Address kCameraSetFixedPosition = 0x50BEC0;
inline constexpr Address kCameraTakeControl = 0x50C8B0;
inline constexpr Address kCameraRestore = 0x50BAB0;
// CCamera::SetNearClipScript(distance); a restore clears it (sdk CCamera.cpp).
inline constexpr Address kCameraSetNearClip = 0x50BF90;
// CEntity's flag bits, and the one that has it drawn (sdk CEntity.h).
inline constexpr int kEntityFlagsOffset = 0x1C;
inline constexpr std::uint32_t kEntityVisibleFlag = 0x80;

}  // namespace multiverse::sa::address

#endif  // GTA_MULTIVERSE_SRC_SA_ADDRESSES_H_
