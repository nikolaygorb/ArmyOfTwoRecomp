#pragma once

#include <cstdint>

#include <rex/ppc.h>

namespace ao2::ue3
{
  // Globals.
  constexpr uint32_t kGEngine = 0x8311F58C;     // UGameEngine*
  constexpr uint32_t kGWorld = 0x83122588;      // UWorld*
  constexpr uint32_t kGObjObjects = 0x8311471C; // TArray<UObject*>: data, count
  constexpr uint32_t kGNames = 0x83101004;      // FName::Names data: entry +16 = chars

  // UObject / UStruct.
  constexpr uint32_t kObjIndex = 4;
  constexpr uint32_t kObjOuter = 40;
  constexpr uint32_t kObjName = 44;
  constexpr uint32_t kObjNameNumber = 48;
  constexpr uint32_t kObjClass = 52;
  constexpr uint32_t kStructSuper = 60;

  // UGameEngine / UGameViewportClient / ULocalPlayer.
  constexpr uint32_t kEngineClient = 756;       // UXenonClient
  constexpr uint32_t kEngineGamePlayers = 760;  // TArray<ULocalPlayer*>
  constexpr uint32_t kEngineViewport = 772;     // UGameViewportClient
  constexpr uint32_t kViewportLocalPlayer = 268; // vtable: (client, controller id) -> ULocalPlayer
  constexpr uint32_t kLocalPlayerExec = 60;     // FExec base
  constexpr uint32_t kLocalPlayerActor = 64;    // APlayerController

  // The chars of an object's FName ("" when it has none).
  const char *NameOf(const uint8_t *base, uint32_t object);

  // `object`'s class is `cls` or derives from it.
  bool IsA(const uint8_t *base, uint32_t object, uint32_t cls);

  // `object` is in GObjObjects at its own index: not freed.
  bool IsLiveObject(const uint8_t *base, uint32_t object);

  // The local player of a controller id, as the engine routes input (0: none).
  uint32_t LocalPlayer(PPCContext &ctx, uint8_t *base, uint32_t controller_id);
  uint32_t ControllerOf(PPCContext &ctx, uint8_t *base, uint32_t controller_id);

  // The main menu and the lobby: the world of the package Shell.
  bool InShell(const uint8_t *base);
} // namespace ao2::ue3
