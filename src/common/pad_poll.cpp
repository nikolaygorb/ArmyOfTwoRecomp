#include "common/pad_poll.h"

#include <vector>

#include <rex/system/xthread.h>

namespace ao2::pad_poll
{
  namespace
  {
    struct Ticks
    {
      std::vector<Tick> main, other;
    };

    // Function-local: registrations run during static initialization, in no
    // particular order across files.
    Ticks &Registered()
    {
      static Ticks ticks;
      return ticks;
    }

    void Run(const std::vector<Tick> &ticks, PPCContext &ctx, uint8_t *base)
    {
      for (const Tick tick : ticks)
      {
        tick(ctx, base);
      }
    }
  } // namespace

  Registration::Registration(Tick main, Tick other)
  {
    if (main)
    {
      Registered().main.push_back(main);
    }
    if (other)
    {
      Registered().other.push_back(other);
    }
  }

  void RunMainThread(PPCContext &ctx, uint8_t *base)
  {
    Run(Registered().main, ctx, base);
  }

  void RunOtherThreads(PPCContext &ctx, uint8_t *base)
  {
    Run(Registered().other, ctx, base);
  }

  bool IsMainThread()
  {
    const rex::system::XThread *thread = rex::system::XThread::GetCurrentThread();
    return thread && thread->main_thread();
  }
} // namespace ao2::pad_poll
