#include <rex/ppc/context.h>

#include "game_cvars.h"

// li r5,16 instead of mr r5,r30.
bool Ao2Anisotropic16xHook(PPCRegister &r5)
{
  if (!REXCVAR_GET(ao2_anisotropic_16x))
  {
    return false;
  }
  r5.u64 = 16;
  return true;
}
