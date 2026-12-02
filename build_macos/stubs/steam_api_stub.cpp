// Minimal 64-bit ARM64 Steamworks API stub for offline Portal 2 macOS bringup.
#include <stdint.h>
#include <stddef.h>

extern "C" {

bool SteamAPI_Init() { return false; }
bool SteamAPI_InitSafe() { return false; }
void SteamAPI_Shutdown() {}
bool SteamAPI_IsSteamRunning() { return false; }
bool SteamAPI_RestartAppIfNecessary(uint32_t) { return false; }
void SteamAPI_RunCallbacks() {}
void SteamAPI_RegisterCallback(void *, int) {}
void SteamAPI_UnregisterCallback(void *) {}
void SteamAPI_RegisterCallResult(void *, uint64_t) {}
void SteamAPI_UnregisterCallResult(void *, uint64_t) {}
void SteamAPI_SetMiniDumpComment(const char *) {}
void SteamAPI_WriteMiniDump(uint32_t, void *, uint32_t) {}
void SteamAPI_SetBreakpadAppID(uint32_t) {}
void SteamAPI_UseBreakpadCrashHandler(char const *, char const *, char const *, bool, void *, void *) {}
int32_t SteamAPI_GetHSteamPipe() { return 0; }
int32_t GetHSteamPipe() { return 0; }
int32_t SteamAPI_GetHSteamUser() { return 0; }
void SteamAPI_SetTryCatchCallbacks(bool) {}
int32_t SteamGameServer_GetHSteamPipe() { return 0; }
int32_t SteamGameServer_GetHSteamUser() { return 0; }
bool SteamGameServer_Init(uint32_t, uint16_t, uint16_t, uint16_t, int, const char *) { return false; }
bool SteamGameServer_InitSafe(uint32_t, uint16_t, uint16_t, uint16_t, int, const char *) { return false; }
void SteamGameServer_Shutdown() {}
void SteamGameServer_RunCallbacks() {}
bool SteamGameServer_BSecure() { return false; }
uint64_t SteamGameServer_GetSteamID() { return 0; }
uint32_t SteamGameServer_GetIPCCallCount() { return 0; }

void *SteamClient() { return NULL; }
void *SteamUser() { return NULL; }
void *SteamFriends() { return NULL; }
void *SteamUtils() { return NULL; }
void *SteamMatchmaking() { return NULL; }
void *SteamUserStats() { return NULL; }
void *SteamApps() { return NULL; }
void *SteamNetworking() { return NULL; }
void *SteamMatchmakingServers() { return NULL; }
void *SteamRemoteStorage() { return NULL; }
void *SteamScreenshots() { return NULL; }
void *SteamHTTP() { return NULL; }
void *SteamController() { return NULL; }
void *SteamUGC() { return NULL; }
void *SteamGameServer() { return NULL; }
void *SteamGameServerUtils() { return NULL; }
void *SteamGameServerNetworking() { return NULL; }
void *SteamGameServerStats() { return NULL; }
void *SteamGameServerHTTP() { return NULL; }
void *SteamMasterServerUpdater() { return NULL; }
void *g_pSteamClientGameServer = NULL;
void *SteamInternal_CreateInterface(const char *) { return NULL; }

} // extern "C"
