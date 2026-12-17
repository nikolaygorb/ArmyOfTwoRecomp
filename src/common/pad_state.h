#pragma once

#include <cstdint>

#include <rex/ppc.h>

// Every pad read of the game goes through XInputGetState (sub_82A3AD70); the
// modules that change what it reads register here.
namespace ao2::pad_state
{
  constexpr uint32_t kMaxUsers = 4;

  // XINPUT_STATE (big-endian): wButtons at +4.
  constexpr uint32_t kButtons = 4;
  constexpr uint16_t kDpadUp = 0x0001;
  constexpr uint16_t kDpadDown = 0x0002;
  constexpr uint16_t kDpadLeft = 0x0004;
  constexpr uint16_t kDpadRight = 0x0008;
  constexpr uint16_t kStart = 0x0010;
  constexpr uint16_t kButtonA = 0x1000;
  constexpr uint16_t kButtonB = 0x2000;

  // After the read: ctx.r3 is its result (0: a pad is there), `state` the
  // XINPUT_STATE it filled in.
  using Filter = void (*)(PPCContext &ctx, uint8_t *base, uint32_t user, uint32_t state);

  // At static initialization: const ao2::pad_state::Registration kFilter{&OnPadState};
  struct Registration
  {
    explicit Registration(Filter filter);
  };

  uint16_t Buttons(const uint8_t *base, uint32_t state);
  // Also makes a read without a pad one of an idle, connected pad.
  void SetButtons(PPCContext &ctx, uint8_t *base, uint32_t state, uint16_t buttons);
} // namespace ao2::pad_state
