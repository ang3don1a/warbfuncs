#pragma once

#include <cstdint>

namespace wb {
namespace addr {

// addresses below start out on GOG. Init selects the build before any game calls.
constexpr uint32_t kExpectedPeTimestamp = 0x5B97CA23u;
constexpr uint32_t kSteamPeTimestamp = 0x5B97CA7Cu;
inline uintptr_t kVersionStringVa = 0x0080F640u;
inline uintptr_t kLauncherDialogSlot = 0x0060C1E7u;

inline uintptr_t kCurMissionPtr        = 0x008B2F3Cu; // wb::mission**
inline uintptr_t kCurGamePtr           = 0x008B2F40u; // wb::game**
inline uintptr_t kTimersArray          = 0x008B3168u; // int64_t timers[NUM_TIMERS] (idx 0=real, 1=map)
inline uintptr_t kTimerScaleDouble     = 0x007BC528u; // double (ticks per unit)
inline uintptr_t kModuleTimeMultiplier = 0x00A69E2Cu; // float (from module.ini time_multiplier)
inline uintptr_t kFrameDeltaTime       = 0x02DA3264u; // float (clamped dt per frame)

inline uintptr_t kWindowManager        = 0x00866F48u; // rgl::window_manager*
inline uintptr_t kWindowManagerTyping  = 0x0086B88Cu; // uint8_t (1 while typing in textbox)

inline uintptr_t kInputManager         = 0x008DD128u; // wb::input_manager*
inline uintptr_t kKeysDownArray        = 0x008DD134u; // int keys_down[256] (indexed by DIK_*)
inline uintptr_t kPrevKeysDownArray    = 0x008DD534u; // int prev_keys_down[256]

inline uintptr_t kGameScreen           = 0x00DD4790u; // wb::game_screen (game_windows[32])
inline uintptr_t kOpenWindowsDeque     = 0x00DD4810u; // stl::deque<int> open_windows
inline uintptr_t kOpenWindowsSize      = 0x00DD482Cu; // uint32_t open_windows._Mysize
inline uintptr_t kMetaMissionPtr       = 0x00DD30E8u; // wb::meta_mission*
inline uintptr_t kMetaMissionScenePtr  = 0x00DD2C34u; // rgl::scene** (campaign map scene)
inline uintptr_t kMetaMissionPending   = 0x00DD3124u; // uint32_t pending screen flags
inline uintptr_t kMetaMissionCurMenu   = 0x00DD33ACu; // int cur_menu_no mirror
inline uintptr_t kMeetingRedirActive   = 0x008B2F30u; // uint8_t meeting_redirector.active
inline uintptr_t kMeetingRedirEvent    = 0x008B2F34u; // int meeting_redirector.event_no
inline uintptr_t kMeetingRedirMenu     = 0x008B2F38u; // int meeting_redirector.menu_no
inline uintptr_t kGlobalVarsSlotMgr    = 0x00DCBDFCu; // wb::slot_manager basic_game.global_variables
inline uintptr_t kGlobalVarsFirstPtr   = 0x00DCBE00u; // int64_t* _Myfirst
inline uintptr_t kGlobalVarsLastPtr    = 0x00DCBE04u; // int64_t* _Mylast

// Module System VM, registers, item_kinds, audio & D3D9 globals (verified 1.174 GOG)
inline uintptr_t kBasicGame            = 0x00DCB5C8u; // wb::basic_game*
inline uintptr_t kFixedPointMult       = 0x00DCBD68u; // int fixed_point_multiplier
inline uintptr_t kVmSkipOr             = 0x008B2CB8u; // shared with native conditions
inline uintptr_t kVmRegisters          = 0x00DCBE10u; // int64_t reg[128]
inline uintptr_t kVmPositions          = 0x00DCC210u; // rgl::matrix pos[128], translation at +0x30
inline uintptr_t kVmStringRegisters    = 0x00DCE210u; // rgl::string sreg[128] (stride 0x90)
inline uintptr_t kScriptsPtr           = 0x00DD4878u; // wb::script* (stride 0x134)
inline uintptr_t kNumScripts           = 0x00DD487Cu; // int num_scripts
inline uintptr_t kItemKindsPtr         = 0x008B31F4u; // wb::item_kind* (stride 0xC38)
inline uintptr_t kNumItemKinds         = 0x008B31F8u; // int num_item_kinds
inline uintptr_t kSoundManager         = 0x01D98C40u; // wb::sound_manager*
inline uintptr_t kD3D9DevicePtr        = 0x00A699A0u; // IDirect3DDevice9**
inline uintptr_t kD3D9BackBufferPtr    = 0x00A6988Cu; // IDirect3DSurface9**

// Functions
inline uintptr_t kCoreGameRunFrame     = 0x005B83A0u; // __thiscall void(void* core_game)
inline uintptr_t kOpenWindowsBack      = 0x00406F70u; // __thiscall int*(void* deque)
inline uintptr_t kGameUpdateMap        = 0x005DA0D0u; // __thiscall void(wb::game*, float dt)
inline uintptr_t kMapWindowRun         = 0x00604FB0u; // __thiscall void(void* map_window, float dt)
inline uintptr_t kInitialWinOpen       = 0x005C5B00u; // __thiscall void(void* initial_window)
inline uintptr_t kInitialWinRun        = 0x005B3400u; // __thiscall void(void* initial_window, float dt)
inline uintptr_t kCreateMenuButton     = 0x0057F130u; // __cdecl void*(void* container, const RglString*, const RglString*, ...)
inline uintptr_t kCreateContainerWidget= 0x005BA360u; // __cdecl void*(const RglString* name, uint8_t defaultBg)
inline uintptr_t kCreateMediumButton   = 0x005BFC80u; // __cdecl void*(void* container, const RglString* id, const RglString* text, float x, float y, float scale)
inline uintptr_t kCreateLabel          = 0x0045A3E0u; // __cdecl void*(void* container, const RglString* id, const RglString* text, const float* x, const float* y, const float* scale)
inline uintptr_t kCreateTextBox        = 0x0045A570u; // __cdecl void*(void* container, const RglString* id, const RglString* text, const float* x, const float* y, const float* w, const float* scale, const uint32_t* flags)
inline uintptr_t kWidgetSetPos         = 0x004568C0u; // __thiscall void(void* widget, const float pos2[2])
inline uintptr_t kResourceMgr          = 0x00866890u; // rgl::resource_manager*
inline uintptr_t kResMgrGetMesh        = 0x0043CA30u; // __thiscall void*(void* resMgr, const RglString* meshName)
inline uintptr_t kMeshCreateCopy       = 0x0041BD60u; // __thiscall void*(void* mesh)

inline uintptr_t kPartiesFirstValid    = 0x004DC4F0u; // __thiscall int(void* hash_vec)
inline uintptr_t kPartiesNextValid     = 0x004DC470u; // __thiscall void(void* hash_vec, int* id)
inline uintptr_t kPartiesFindRawIndex  = 0x0049DF80u; // __thiscall int(void* hash_vec, int id)
inline uintptr_t kPartiesAt            = 0x004A2520u; // __thiscall wb::party*(void* hash_vec, int id)

inline uintptr_t kGameSpawnParty       = 0x00555490u; // __thiscall int(wb::game*, float x, float y, int tmpl, float radius)
inline uintptr_t kGameRemoveParty      = 0x00547BE0u; // __thiscall void(wb::game*, int party_no) [ret 4]
inline uintptr_t kGameStartEncounter   = 0x005554E0u; // __thiscall bool(wb::game*, int party1, int party2)
inline uintptr_t kGameCreateMapEvent   = 0x00554C80u; // __thiscall int(wb::game*, const float* pos2, int p1, int p2) [ret 12]
inline uintptr_t kGameCreateMapEvEnt   = 0x00554100u; // __thiscall void(wb::game*, int event_no) [creates crossed-swords 3D entity]
inline uintptr_t kMapEventsRemove      = 0x0055A420u; // __thiscall void(void* map_events_vec, int event_no) [ret 4]
inline uintptr_t kMapEventFinish       = 0x0055A830u; // __thiscall void(wb::map_event*) [6-byte prologue, ret 0]
inline uintptr_t kSceneRemoveEntity    = 0x004457B0u; // __thiscall void(rgl::scene*, int entity_no) [ret 4]
inline uintptr_t kPartyLeaveCurBattle  = 0x0055B260u; // __thiscall void(wb::party*)
inline uintptr_t kGamePartyAddMembers  = 0x0054B850u; // __thiscall int(wb::game*, int party_no, int troop_no, int count, int flags)
inline uintptr_t kGameAttachParty      = 0x0054BA40u; // __thiscall void(wb::game*, int party_no, int target_party_no)
inline uintptr_t kGameDetachParty      = 0x00547310u; // __thiscall void(wb::game*, int party_no)
inline uintptr_t kMeetingRedirRun      = 0x00604040u; // __thiscall void(void* meeting_redirector, uint8_t* outHandled)
inline uintptr_t kMetaMissionEndEnc    = 0x0058DC70u; // __thiscall void(void* meta_mission)
inline uintptr_t kPartySetName         = 0x0053B890u; // __thiscall void(wb::party*, const rgl::string*)
inline uintptr_t kPartyClear           = 0x0054AA00u; // __thiscall void(wb::party*, const int* preserveHero)
inline uintptr_t kPartyStackAt         = 0x0049DF70u; // __thiscall PartyStack*(void* stacks_vec, int idx)
inline uintptr_t kPartyUpdateMovePath  = 0x005582F0u; // __thiscall void(wb::party*)
inline uintptr_t kPartyUpdateEntityPos = 0x00556B70u; // __thiscall void(wb::party*)
inline uintptr_t kPartyUpdateVisuals   = 0x0055D3E0u; // __thiscall void(wb::party*) (speed + map_legend_mesh)
inline uintptr_t kGameUpdatePartyVis   = 0x0058C9A0u; // __thiscall void(wb::game*, float timeMult)
inline uintptr_t kMetaSceneUpdate      = 0x0044A410u; // __thiscall void(rgl::scene*, float dt)
inline uintptr_t kGameUpdateLighting1  = 0x00585220u; // __thiscall void(wb::game*)
inline uintptr_t kGameUpdateLighting2  = 0x00584C80u; // __thiscall void(wb::game*)
inline uintptr_t kRglOrientIdentity    = 0x004142C0u; // __cdecl float*(float* out12)
inline uintptr_t kRglOrientRotateZ     = 0x004237F0u; // __thiscall void(float* orient12, const float* rad)
inline uintptr_t kMeshSetVertexAnim    = 0x0049B810u; // __thiscall void(void* mesh, const float* frame)
inline uintptr_t kMeshUpdateVertexAnim = 0x00419630u; // __thiscall void(void* mesh) (enable vertex anim)
inline uintptr_t kMeshDisableVertexAnim= 0x00419650u; // __thiscall void(void* mesh) (disable vertex anim)
inline uintptr_t kMeshHasVertexAnim    = 0x00555910u; // __thiscall bool(void* mesh)
inline uintptr_t kSlotMgrResize        = 0x0054A700u; // __thiscall void(void* slot_mgr, const int* newSize)
inline uintptr_t kExecHardcodedScript  = 0x00487610u; // __thiscall bool(wb::game*, int id, int p1, int p2)
inline uintptr_t kStatementBlockExec   = 0x00538D10u; // __thiscall bool(void* sb, int ctxFlags, int depth, const int* nParams, int64_t* params, int dbg)
inline uintptr_t kOperationExecute     = 0x00518780u; // __thiscall bool(wb::Operation*, int64_t* locals, int* ctxFlags, int* errCnt)
inline uintptr_t kOperationExecuteCall = 0x00555808u; // operation::execute call site
inline uintptr_t kOpGetOperandValue    = 0x005177E0u; // __thiscall int64_t(wb::Operation*, int64_t* locals, const int* idx, int* outTag)
inline uintptr_t kOpSetReturnValue     = 0x00518230u; // __thiscall void(wb::Operation*, int64_t* locals, const int64_t* val)
inline uintptr_t kItemKindLoad         = 0x004DD430u; // __thiscall void(void* item_kind, void* stream, int ver)
inline uintptr_t kMissionGroundElev    = 0x0053D580u; // __thiscall float(wb::mission*, const float pos3[3])
inline uintptr_t kMissionGetCamera     = 0x0053CDF0u; // __thiscall float*(wb::mission*, float outMat16[16])
inline uintptr_t kSoundDataInit        = 0x00451F30u; // __thiscall void(void* sndData, int flags)
inline uintptr_t kSoundPlay            = 0x004DCD00u; // __thiscall void(void* sound_mgr, int soundNo, void* sndData, int* variation)
inline uintptr_t kSaveBackbuffer       = 0x00569AE0u; // __cdecl bool(const char* path, int d3dxFmt)
inline uintptr_t kMetaMissionSetMenu   = 0x0058EEE0u; // __thiscall void(void* meta_mission, int menuNo)
inline uintptr_t kMissionStart         = 0x005B3210u; // __thiscall void(wb::mission*, int tmpl, int site, int flags, ...)
inline uintptr_t kMissionSetupWeather  = 0x004E2000u; // __thiscall void(wb::mission*) [7-byte prologue]
inline uintptr_t kMetaMissionStart     = 0x005B32F0u; // __thiscall void(void* meta_mission)
inline uintptr_t kMetaMissionStartJump = 0x005B33B0u; // __thiscall void(void* meta_mission, int tmpl, int site, int entry)
inline uintptr_t kMetaMissionPrepScene = 0x005D07C0u; // __thiscall void(void* meta_mission)
inline uintptr_t kTacticalWinPrepare   = 0x0059F600u; // __thiscall void(void* tactical_window)
inline uintptr_t kMissionAgentsAt      = 0x0040F3C0u; // __thiscall wb::agent*(void* agents_vec, int agentNo)
inline uintptr_t kMissionSpawnAgent    = 0x00553E80u; // __thiscall int(wb::mission*, int troopNo)
inline uintptr_t kMissionAddAgent      = 0x00514AB0u; // __thiscall int(wb::mission*, 15 args), ret 60
inline uintptr_t kMissionFinish        = 0x0046DE00u; // __thiscall void(wb::mission*, int delay) [verified opcode 1907]
inline uintptr_t kMissionAddMissile    = 0x004EF3A0u; // __thiscall int(wb::mission*, ...) [ret 36]
inline uintptr_t kMissionMissileCall1  = 0x004EFF99u; // call 0x4EF3A0 (ranged shot 1)
inline uintptr_t kMissionMissileCall2  = 0x004F0120u; // call 0x4EF3A0 (ranged shot 2)
inline uintptr_t kAgentSetMovementDirF = 0x0049D7B0u; // __thiscall void(wb::agent*, const float* yawRad) [ret 4]
inline uintptr_t kAgentSetLookDir      = 0x0049D860u; // __thiscall void(wb::agent*, const float* fwd4)
inline uintptr_t kAgentUpdatePhysPos   = 0x004D45F0u; // __thiscall void(wb::agent*, int)
inline uintptr_t kAgentSetAnimation    = 0x004A8050u; // __thiscall void(wb::agent*, const int* ch, const int* animNo)
inline uintptr_t kAgentGetTeam         = 0x0049DC30u; // __thiscall int(wb::agent*)
inline uintptr_t kAgentSetTeam         = 0x004F9E30u; // __thiscall void(wb::agent*, const int* teamNo)
inline uintptr_t kAgentSetWieldedSlot  = 0x004A1720u; // __thiscall void(wb::agent*, const int* hand, const int* slotIdx) [ret 8]
inline uintptr_t kAgentUpdateWeapons   = 0x004B0B90u; // __thiscall void(wb::agent*) [ret 0: attach weapon mesh to hand]
inline uintptr_t kAgentUpdateMetaMesh  = 0x004CABC0u; // __thiscall void(wb::agent*) [ret 0: update scabbards/meta_meshes]
inline uintptr_t kAgentSetAttackAction = 0x004A0680u; // __thiscall void(wb::agent*, const int* dir) [ret 4]
inline uintptr_t kAgentSetDefendAction = 0x004E1E50u; // __thiscall void(wb::agent*, const int* dir, const float* dur) [ret 8]
inline uintptr_t kAgentUpdateMovement  = 0x004CAF20u; // __thiscall void(wb::agent*, const float* dt, const uint8_t* noAnim) [ret 8]
inline uintptr_t kAgentUpdateMoveCall  = 0x004D7917u; // E8 04 36 FF FF -> sole callsite of agent::update_movement
inline uintptr_t kAgentUpdateAi        = 0x004BFA80u; // __thiscall void(wb::agent*)
inline uintptr_t kAgentUpdateAiCall    = 0x004D7961u; // E8 1A 81 FE FF -> sole callsite of agent::update_ai
inline uintptr_t kAgentUpdateWepAtk    = 0x004ACB50u; // __thiscall void(wb::agent*) [ret 0: local weapon/attack state machine]
inline uintptr_t kAgentUpdateWepAtkCall= 0x004D7ACDu; // E8 7E 50 FD FF -> sole callsite of agent::update_weapons_attack
inline uintptr_t kAgentFadeTimerUpdate = 0x00451D80u; // __thiscall void(void* rgl_timer)
inline uintptr_t kAgentFadeStopSound   = 0x0049B180u; // __thiscall void(wb::agent*)
inline uintptr_t kAgentFadeCleanup     = 0x004B0640u; // __thiscall void(wb::agent*) [opcode 1749 native fade_out]
inline uintptr_t kAgentReceiveBlowPrep = 0x004A5800u; // __thiscall void(wb::agent*, void* blow)
inline uintptr_t kAgentReceiveBlow     = 0x004B74D0u; // __thiscall void(wb::agent*, void* blow, uint8_t* outHit) [ret 8]
inline uintptr_t kAgentCheckDeath      = 0x004BCC30u; // __thiscall void(wb::agent*, float)
inline uintptr_t kAgentBlowInit        = 0x00455600u; // __thiscall void(void* blow)

inline uintptr_t kLoadRglConfig        = 0x0056D8B0u; // __cdecl void()
inline uintptr_t kWriteRglConfig       = 0x00404550u; // __thiscall void(config_manager*, file)
inline uintptr_t kConfigManager        = 0x0085C570u; // wb::config_manager*
inline uintptr_t kLauncherDialogProc   = 0x005D7690u; // INT_PTR CALLBACK(HWND, UINT, WPARAM, LPARAM)
inline uintptr_t kIatShowWindow        = 0x007B93D8u; // BOOL (WINAPI**)(HWND, int)
inline uintptr_t kIatSetForegroundWin  = 0x007B9398u; // BOOL (WINAPI**)(HWND)
inline uintptr_t kIatSetActiveWin      = 0x007B939Cu; // HWND (WINAPI**)(HWND)
inline uintptr_t kPatchSkipBinkIntro   = 0x0060C53Eu; // 6 bytes -> jmp 0x0060C668 (skip binkplay.exe)

inline uintptr_t kRglStringCtorCstr    = 0x00452730u; // __thiscall void(rgl::string*, const char*)
inline uintptr_t kRglStringDtor        = 0x004527A0u; // __thiscall void(rgl::string*)
inline uintptr_t kRglStringAssignCstr  = 0x004528D0u; // __thiscall void(rgl::string*, const char*)
inline uintptr_t kRglStringCStr        = 0x00452800u; // __thiscall const char*(rgl::string*)
inline uintptr_t kDisplayMessage       = 0x00569BC0u; // __cdecl void(const rgl::string*, const uint32_t* color)
inline uintptr_t kGameLogAddMessage    = 0x00461D40u; // __thiscall void(void* winMgr, const rgl::string*, const uint32_t* color, const uint8_t* flag) [ret 12]
inline uintptr_t kGameScreenOpenWindow = 0x0054D820u; // __thiscall void(void* game_screen, int winType) [7-byte prologue]
inline uintptr_t kGameScreenPushWindow = 0x0054B7C0u; // __thiscall void(void* game_screen, int winType) [6-byte prologue]
inline uintptr_t kGameScreenCloseWin   = 0x00591460u; // __thiscall void(void* game_screen)
inline uintptr_t kSaveGame             = 0x0054DFB0u; // __cdecl int(int slot_no, const rgl::string* name), 0 on success
inline uintptr_t kFormatSavegamePath   = 0x0053BDA0u; // __cdecl void(char* outBuf, int slot, const char* modName)
inline uintptr_t kCurModuleNameStr     = 0x02DA2B30u; // rgl::string cur_module_name

// Patch sites
inline uintptr_t kPatchCreateMutexName = 0x007B1380u; // push "has_game_started" -> push 0; nop; nop; nop
inline uintptr_t kPatchMapWinSpaceWait = 0x006062E9u; // je 0x606347 (74 5C) -> jmp 0x606347 (EB 5C)
inline uintptr_t kPatchUpdateMapAuto   = 0x005DA11Bu; // auto-pause branch -> fstp st(0); jmp 0x5DA291
inline uintptr_t kUpdateMapNormalTick  = 0x005DA291u; // normal time_multiplier = module_time_mult * dt

namespace config_off {
constexpr uintptr_t kBattleSize    = 0x0084u; // float, 30 + battle_size * 120 agents
constexpr uintptr_t kStartWindowed = 0x00BCu; // int
constexpr uintptr_t kDisableMusic  = 0x00E4u; // int
constexpr uintptr_t kDisableSound  = 0x00E8u; // int
constexpr uintptr_t kDisplayWidth  = 0x00F4u; // int
constexpr uintptr_t kDisplayHeight = 0x00F8u; // int
} // namespace config_off

// Struct offsets verified in 1.174
namespace game_off {
constexpr uintptr_t kLastSoundHandle = 0x198D8u;
constexpr uintptr_t kSavegameSlot          = 0x00000u; // int
constexpr uintptr_t kMainPartyNo           = 0x006CCu; // int
constexpr uintptr_t kCameraFollowPartyNo   = 0x006D8u; // int
constexpr uintptr_t kCameraFollowEnabled   = 0x006DCu; // uint8_t (bool)
constexpr uintptr_t kPlayerTroopNo         = 0x006E0u; // int
constexpr uintptr_t kPaused                = 0x006E8u; // uint8_t (bool)
constexpr uintptr_t kCurMenuText           = 0x00714u; // rgl::string (formatted active Menu(18) text)
constexpr uintptr_t kWindowRedirects       = 0x007A4u; // stl::vector<window_redirect> (_Myfirst=+0x7A8, _Mylast=+0x7AC)
constexpr uintptr_t kMapEventsVec          = 0x007B4u; // rgl::stable_vector<map_event> (size=+0x7B8, data=+0x7D0)
constexpr uintptr_t kMapEventsSize         = 0x007B8u; // int
constexpr uintptr_t kMapEventsData         = 0x007D0u; // map_event** (chunked by 16, stride 0x118)
constexpr uintptr_t kPartiesHashVec        = 0x007E4u; // rgl::hash_vector<party>
constexpr uintptr_t kPartiesNumCreated     = 0x140C4u; // uint32_t
constexpr uintptr_t kTroopsPtr             = 0x140F0u; // wb::troop*
constexpr uintptr_t kNumTroops             = 0x140F4u; // int
constexpr uintptr_t kEncounteredParty1     = 0x140FCu; // int
constexpr uintptr_t kEncounteredParty2     = 0x14100u; // int
constexpr uintptr_t kEncounteredPartyIsAtk = 0x14104u; // int, opcode 39 checks who attacked
constexpr uintptr_t kStarted               = 0x14124u; // int
constexpr uintptr_t kMapConvStart          = 0x1412Cu; // uint8_t (bool)
constexpr uintptr_t kMapConvToken          = 0x14130u; // int
constexpr uintptr_t kMapConvTroop1         = 0x14134u; // int
constexpr uintptr_t kMapConvTroop2         = 0x14138u; // int
constexpr uintptr_t kFactionsPtr           = 0x1413Cu; // wb::faction*
constexpr uintptr_t kNumFactions           = 0x14140u; // int
constexpr uintptr_t kEnableMainPartyCheck  = 0x14220u; // uint8_t (bool)
constexpr uintptr_t kMainPartyActionType   = 0x14224u; // int
constexpr uintptr_t kDialogBoxTitle        = 0x14228u; // rgl::string
constexpr uintptr_t kDialogBoxText         = 0x142B8u; // rgl::string
constexpr uintptr_t kDialogBoxShow         = 0x14348u; // uint8_t (bool)
constexpr uintptr_t kRestPeriod            = 0x14350u; // float
constexpr uintptr_t kRestInteractive       = 0x14358u; // int (1 = interactive)
constexpr uintptr_t kRestTimeSpeed         = 0x1435Cu; // int/float
constexpr uintptr_t kTerrainSeedVal        = 0x00004u; // int, random battle terrain seed
constexpr uintptr_t kCurMenuNo             = 0x1436Cu; // int
constexpr uintptr_t kCurScreenTroopNo      = 0x14370u; // int, troop on the trade or character screen
constexpr uintptr_t kDateTimerNo           = 0x14390u; // int
constexpr uintptr_t kDateStartVal          = 0x14398u; // int64_t
constexpr uintptr_t kHour                  = 0x143A0u; // int
constexpr uintptr_t kDay                   = 0x143A4u; // int
constexpr uintptr_t kWeek                  = 0x143A8u; // int
constexpr uintptr_t kMonth                 = 0x143ACu; // int
constexpr uintptr_t kYear                  = 0x143B0u; // int
constexpr uintptr_t kSpawnPositionMatrix   = 0x1620Cu; // rgl::matrix (16 floats, 64 bytes)
constexpr uintptr_t kTimeMultiplier        = 0x16250u; // float (frame delta in campaign hours)
constexpr uintptr_t kConsoleMode           = 0x19388u; // int
} // namespace game_off

namespace party_off {
constexpr uintptr_t kValid                 = 0x0004u; // int
constexpr uintptr_t kNo                    = 0x0008u; // int
constexpr uintptr_t kName                  = 0x000Cu; // rgl::string (0x90 bytes)
constexpr uintptr_t kRenamed               = 0x009Cu; // uint8_t
constexpr uintptr_t kId                    = 0x00A0u; // rgl::string (0x90 bytes)
constexpr uintptr_t kPosX                  = 0x0130u; // float
constexpr uintptr_t kPosY                  = 0x0134u; // float
constexpr uintptr_t kDirX                  = 0x0140u; // float
constexpr uintptr_t kDirY                  = 0x0144u; // float
constexpr uintptr_t kBearing               = 0x0150u; // float (radians around Z)
constexpr uintptr_t kRadius                = 0x01E4u; // float
constexpr uintptr_t kLabelTransparency     = 0x01E8u; // float
constexpr uintptr_t kLabelVisible          = 0x01ECu; // int
constexpr uintptr_t kFactionNo             = 0x01F0u; // int
constexpr uintptr_t kMorale                = 0x0200u; // float
constexpr uintptr_t kEventNo               = 0x020Cu; // int
constexpr uintptr_t kPartyTemplateNo       = 0x0210u; // int
constexpr uintptr_t kMenuNo                = 0x0214u; // int
constexpr uintptr_t kFlags                 = 0x0238u; // uint64_t
constexpr uintptr_t kStacksVec             = 0x0240u; // stl::vector<party_stack>
constexpr uintptr_t kNumStacks             = 0x0250u; // int
constexpr uintptr_t kUpdateSpeed           = 0x0260u; // uint8_t
constexpr uintptr_t kUpdateFlags           = 0x0261u; // uint8_t
constexpr uintptr_t kAttachedPartiesVec    = 0x0264u; // stl::vector<int> (_Myfirst=+0x268, _Mylast=+0x26C)
constexpr uintptr_t kAttachedToPartyNo     = 0x0274u; // int
constexpr uintptr_t kBehaviorUpdateTime    = 0x0290u; // float
constexpr uintptr_t kAiDefaultBehavior     = 0x0294u; // int
constexpr uintptr_t kAiDefaultBehaviorObj  = 0x0298u; // int
constexpr uintptr_t kAiTargetPosX          = 0x029Cu; // float
constexpr uintptr_t kAiTargetPosY          = 0x02A0u; // float
constexpr uintptr_t kMoveMode              = 0x02D0u; // int
constexpr uintptr_t kMoveTargetPartyNo     = 0x02D4u; // int
constexpr uintptr_t kMoveTargetPosX        = 0x02DCu; // float
constexpr uintptr_t kMoveTargetPosY        = 0x02E0u; // float
constexpr uintptr_t kDestinationPosX       = 0x0320u; // float
constexpr uintptr_t kDestinationPosY       = 0x0324u; // float
constexpr uintptr_t kCurFacePtr            = 0x5330u; // rgl::manifold_face*
constexpr uintptr_t kCurTerrainType        = 0x5334u; // int (0=water, 1=mountain, 8=river, 9=mtn_forest, 15=deep_water)
constexpr uintptr_t kEntityPtr             = 0x5378u; // rgl::strategic_entity*
constexpr uintptr_t kSlotsMgr              = 0x5390u; // wb::slot_manager (_Myfirst=+0x5394, _Mylast=+0x5398)
constexpr uintptr_t kMapIconMesh           = 0x53A4u; // rgl::mesh*
constexpr uintptr_t kBannerMesh            = 0x53A8u; // rgl::mesh*
} // namespace party_off

namespace troop_off {
constexpr uintptr_t kStride                = 0x0FC8u;
constexpr uintptr_t kRenamed               = 0x0000u; // uint8_t
constexpr uintptr_t kName                  = 0x0004u; // rgl::string
constexpr uintptr_t kNamePlural            = 0x0094u; // rgl::string
constexpr uintptr_t kFlags                 = 0x0248u; // uint64_t (tf_hero = 0x10)
constexpr uintptr_t kFactionNo             = 0x0264u; // int
constexpr uintptr_t kAttributes            = 0x0270u; // int[4] (STR, AGI, INT, CHA)
constexpr uintptr_t kSkills                = 0x0280u; // uint32_t[6] (4-bit nibbles)
constexpr uintptr_t kProficiencies         = 0x0298u; // float[7]
constexpr uintptr_t kExperience            = 0x02B4u; // int
constexpr uintptr_t kHealth                = 0x02B8u; // float
constexpr uintptr_t kSkillPoints           = 0x02BCu; // int
constexpr uintptr_t kAttributePoints       = 0x02C0u; // int
constexpr uintptr_t kProficiencyPoints     = 0x02C4u; // int
constexpr uintptr_t kLevel                 = 0x02C8u; // int
constexpr uintptr_t kInventoryItems        = 0x02D0u; // wb::Item[96] (0x300 bytes)
constexpr uintptr_t kGold                  = 0x05D0u; // int
constexpr uintptr_t kFaceKeys1             = 0x05E0u; // wb::face_keys (uint64_t[4], 32 bytes — verified in 1.174)
constexpr uintptr_t kFaceKeys2             = 0x0600u; // wb::face_keys (uint64_t[4], 32 bytes — verified in 1.174)
constexpr uintptr_t kEquippedItems         = 0x0F68u; // wb::Item[10] (0x50 bytes)
constexpr uintptr_t kSlotsMgr              = 0x0FB8u; // wb::slot_manager (_Myfirst=+0xFBC, _Mylast=+0xFC0)
} // namespace troop_off

namespace faction_off {
constexpr uintptr_t kStride                = 0x0CA4u;
constexpr uintptr_t kName                  = 0x0000u; // rgl::string
constexpr uintptr_t kRenamed               = 0x0090u; // uint8_t
constexpr uintptr_t kId                    = 0x0094u; // rgl::string
constexpr uintptr_t kFlags                 = 0x0124u; // int
constexpr uintptr_t kColor                 = 0x0128u; // uint32_t ARGB
constexpr uintptr_t kRelations             = 0x012Cu; // float[128]
constexpr int kRelationCount = 128;
constexpr uintptr_t kSlotsMgr              = 0x034Cu; // wb::slot_manager (_Myfirst=+0x350, _Mylast=+0x354)
} // namespace faction_off

namespace mission_off {
constexpr uintptr_t kAgentsVec             = 0x0004u; // rgl::stable_vector<agent>
constexpr uintptr_t kAgentsSize            = 0x0008u; // int
constexpr uintptr_t kAgentsData            = 0x0020u; // agent** (chunked by 16, stride 0x6200)
constexpr uintptr_t kPlayerAgentNo         = 0x0094u; // int
constexpr uintptr_t kCurMetaMissionSeqNo   = 0xA290u; // int (terrain RNG seed input: seq % 3)
constexpr uintptr_t kCurMissionTemplateNo  = 0xB7F8u; // int
constexpr uintptr_t kCurSiteNo             = 0xB7FCu; // int
constexpr uintptr_t kCurEntryPointNo       = 0xB800u; // int
constexpr uintptr_t kMainPartyRole         = 0xBC10u; // int
constexpr uintptr_t kEnemySide             = 0xBC14u; // int
constexpr uintptr_t kFlags                 = 0xC5B8u; // uint32_t
constexpr uintptr_t kWeatherDayTime        = 0xC698u; // float (0..24)
constexpr uintptr_t kWeatherManifoldFace   = 0xC69Cu; // int
constexpr uintptr_t kWeatherPrecipStrength = 0xC6B0u; // float
constexpr uintptr_t kWeatherPrecipType     = 0xC6B4u; // int
constexpr uintptr_t kWeatherTerrainType    = 0xC6B8u; // int
constexpr uintptr_t kWeatherSkyboxNo       = 0xC6BCu; // int
constexpr uintptr_t kWeatherFogFar         = 0xC6C0u; // float
constexpr uintptr_t kConvPendingAgentNo    = 0xC6D0u; // int (set when player presses F on an agent; -1 = none)
constexpr uintptr_t kMissionObjectsSize    = 0xC75Cu; // int (rgl::stable_vector<mission_object>.size)
constexpr uintptr_t kMissionObjectsData    = 0xC778u; // mission_object** (chunked by 16, stride 0x298)
} // namespace mission_off

namespace mission_obj_off {
constexpr uintptr_t kStride                = 0x0298u;
constexpr uintptr_t kValid                 = 0x0004u; // int
constexpr uintptr_t kNo                    = 0x0008u; // int
constexpr uintptr_t kPosition              = 0x0018u; // rgl::matrix (16 floats, 64 bytes)
constexpr uintptr_t kScale                 = 0x0158u; // float[4]
constexpr uintptr_t kAnimState             = 0x0168u; // int (>=0 while animating)
constexpr uintptr_t kSubKind               = 0x01B0u; // int (scene_prop_no)
constexpr uintptr_t kEntityPtr             = 0x0254u; // rgl::entity*
} // namespace mission_obj_off

namespace map_event_off {
constexpr uintptr_t kStride                = 0x0118u;
constexpr uintptr_t kValid                 = 0x0004u; // int (1 = active)
constexpr uintptr_t kNo                    = 0x0008u; // int
constexpr uintptr_t kType                  = 0x0010u; // int (1=battle, 2=siege, 3=raid)
constexpr uintptr_t kPosX                  = 0x00A4u; // float
constexpr uintptr_t kPosY                  = 0x00A8u; // float
constexpr uintptr_t kEntityPtr             = 0x00D0u; // rgl::strategic_entity*
constexpr uintptr_t kAttackerPartyNo       = 0x00D4u; // int
constexpr uintptr_t kDefenderPartyNo       = 0x00D8u; // int
constexpr uintptr_t kNumTroops             = 0x00F8u; // int
} // namespace map_event_off

namespace agent_off {
constexpr uintptr_t kStride                = 0x6200u;
constexpr uintptr_t kValid                 = 0x0004u; // int (1 = valid)
constexpr uintptr_t kNo                    = 0x0008u; // int
constexpr uintptr_t kMovementDir           = 0x0010u; // float[4]
constexpr uintptr_t kMovementDirF          = 0x0020u; // float (yaw radians)
constexpr uintptr_t kType                  = 0x0028u; // int (0=human, 1=horse)
constexpr uintptr_t kStatus                = 0x0030u; // int (1=alive, 4=wounded, 5=dead)
constexpr uintptr_t kPosition              = 0x0040u; // float[4] (x, y, z, w)
constexpr uintptr_t kMovementDirFChange    = 0x006Cu; // float
constexpr uintptr_t kLookDirChange         = 0x0070u; // float
constexpr uintptr_t kSlotsMgr              = 0x0104u; // wb::slot_manager (_Myfirst=+0x108, _Mylast=+0x10C)
constexpr uintptr_t kHorseAgentNo          = 0x0114u; // int
constexpr uintptr_t kRiderAgentNo          = 0x0118u; // int
constexpr uintptr_t kMovementFlags         = 0x0130u; // uint32_t
constexpr uintptr_t kController            = 0x0270u; // int (0=other/scripted, 1=bot, 2=human)
constexpr uintptr_t kTroopNo               = 0x0298u; // int
constexpr uintptr_t kSpeedX                = 0x02BCu; // float (local lateral speed)
constexpr uintptr_t kSpeedY                = 0x02C0u; // float (local forward speed)
constexpr uintptr_t kWalkState             = 0x02D0u; // int (horse gait 0=stand..5=gallop)
constexpr uintptr_t kActionCh0             = 0x06B4u; // int action_no (stride 0x30)
constexpr uintptr_t kActionCh1             = 0x06E4u; // int action_no
constexpr uintptr_t kTeamNo                = 0x07B4u; // int
constexpr uintptr_t kItems                 = 0x07D4u; // wb::ItemSlot[10] (verified at 0x004A1742)
constexpr uintptr_t kWieldedItems          = 0x0830u; // int[2] ([0]=right hand slot, [1]=left hand/shield slot; -1=sheathed)
constexpr uintptr_t kWieldedEquippedItems  = 0x0838u; // int[2], keep in sync with kWieldedItems
constexpr uintptr_t kEntityPtr             = 0x0868u; // rgl::strategic_entity*, can be null after fade
constexpr uintptr_t kAttackAction          = 0x59E8u; // int
constexpr uintptr_t kDefendAction          = 0x59ECu; // int
constexpr uintptr_t kRotationSpeed         = 0x5FB0u; // float
constexpr uintptr_t kNoDynamics            = 0x5FF4u; // uint8_t (bool)
constexpr uintptr_t kHitPointsMax          = 0x5FFCu; // float
constexpr uintptr_t kHitPointsFloat        = 0x6000u; // float
constexpr uintptr_t kNoDeathKnockdown      = 0x6008u; // uint8_t (bool)
constexpr uintptr_t kFadeOutTimer          = 0x6048u; // rgl::timer
constexpr uintptr_t kFadeOutStatus         = 0x60DCu; // int (2=active, 3=fading)
constexpr uintptr_t kFadeOutFlag           = 0x60F0u; // int (1=fade out)
} // namespace agent_off

namespace item_kind_off {
constexpr uintptr_t kStride                = 0x0C38u;
constexpr uintptr_t kNamePlural            = 0x0000u; // rgl::string
constexpr uintptr_t kName                  = 0x0090u; // rgl::string
constexpr uintptr_t kId                    = 0x0120u; // rgl::string
constexpr uintptr_t kSlotsMgr              = 0x01F4u; // wb::slot_manager
constexpr uintptr_t kNumMeshes             = 0x0208u; // int
constexpr uintptr_t kProperties            = 0x0BD0u; // uint64_t (itp_*)
constexpr uintptr_t kCapabilities          = 0x0BD8u; // uint64_t (itc_*)
constexpr uintptr_t kValue                 = 0x0BE0u; // int (base price)
constexpr uintptr_t kModifiers             = 0x0BE8u; // uint64_t (imodbits_*)
constexpr uintptr_t kHitPoints             = 0x0BF0u; // int
constexpr uintptr_t kDifficulty            = 0x0BF4u; // int
constexpr uintptr_t kSpeedRating           = 0x0BF8u; // int
constexpr uintptr_t kMissileSpeed          = 0x0BFCu; // int
constexpr uintptr_t kHeadArmor             = 0x0C00u; // int
constexpr uintptr_t kBodyArmor             = 0x0C04u; // int
constexpr uintptr_t kLegArmor              = 0x0C08u; // int
constexpr uintptr_t kWeight                = 0x0C0Cu; // float
constexpr uintptr_t kWeaponLength          = 0x0C10u; // int
constexpr uintptr_t kMaxAmmo               = 0x0C14u; // int
constexpr uintptr_t kThrustDamage          = 0x0C18u; // int
constexpr uintptr_t kSwingDamage           = 0x0C1Cu; // int
constexpr uintptr_t kAbundance             = 0x0C24u; // int
} // namespace item_kind_off

namespace script_off {
constexpr uintptr_t kStride                = 0x0134u;
constexpr uintptr_t kId                    = 0x0004u; // rgl::string
constexpr uintptr_t kStatementBlock        = 0x0098u; // wb::statement_block
} // namespace script_off

namespace blow_off {
constexpr uintptr_t kFlags                 = 0x0000u; // uint32_t
[[deprecated("use kFlags")]] constexpr uintptr_t kTime = kFlags;
constexpr uintptr_t kOwnerNo               = 0x0004u; // int (attacker agent_no)
constexpr uintptr_t kPosition              = 0x0008u; // float[3]
constexpr uintptr_t kDirection             = 0x0018u; // float[3]
constexpr uintptr_t kRawDamage             = 0x0040u; // float
constexpr uintptr_t kDamage                = 0x0044u; // float
constexpr uintptr_t kSoakedDamage          = 0x0048u; // int
constexpr uintptr_t kDamageType            = 0x004Cu; // int (0=cut, 1=pierce, 2=blunt)
constexpr uintptr_t kItemNo                = 0x0050u; // int
constexpr uintptr_t kIsMissile             = 0x005Cu; // uint8_t
} // namespace blow_off

} // namespace addr
} // namespace wb
