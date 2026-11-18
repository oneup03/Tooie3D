// Included by the recompiled functions (banjotooie.us.toml's and
// patches.toml's trace_mode): TRACE_ENTRY at each function's start,
// TRACE_RETURN before each return.
#ifndef TOOIE_TRACE_H
#define TOOIE_TRACE_H

// The 3DS build's preemption check (rt64-3ds's runtime patches, nmr 0025):
// when a host thread has queued an external event (a VI retrace, a task's
// completion, a timer), the runtime delivers it here and switches to a woken
// higher-priority game thread, as the console's interrupt would have.
extern unsigned int ultramodern_preempt_pending;
extern void ultramodern_preempt(unsigned char* rdram);
#define TRACE_PREEMPT_CHECK() \
    if (*(volatile unsigned int*)&ultramodern_preempt_pending) { \
        ultramodern_preempt(rdram); \
    }

#ifdef TOOIE_GAME_PROFILE
// The function running, for rt64-3ds's sampling profile of the game
// (settings.ini's dbg_profile=2): set at entry, the caller's put back at
// return. Only with TOOIE_GAME_PROFILE=ON (platform/3ds/CMakeLists.txt).
extern const char* volatile recomp3ds_trace_func;
#define TRACE_ENTRY() \
    TRACE_PREEMPT_CHECK() \
    const char* const trace_prev_ = recomp3ds_trace_func; \
    recomp3ds_trace_func = __func__;
#define TRACE_RETURN() \
    recomp3ds_trace_func = trace_prev_;
#else
#define TRACE_ENTRY() TRACE_PREEMPT_CHECK()
#define TRACE_RETURN()
#endif

#endif
