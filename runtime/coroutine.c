// Coroutines of vstdlib (Coroutine_Create/Continue/YieldToMain...), used by
// the job system linked into L4D2's matchmaking.so.
//
// Valve's implementation runs a coroutine on the caller's stack and switches
// with setjmp/longjmp after copying the stack aside, so resuming one longjmps
// into frames that have already returned. Recompiled code keeps its frames on
// the host stack too, which nonlocal.c cannot rewind (it traps: "longjmp to a
// frame that has already returned"). These native replacements
// (tools/lift.py, NATIVE_OVERRIDES) give each coroutine its own host thread
// and guest stack instead. Exactly one side runs at a time: Continue hands
// over and waits until the coroutine yields or returns; YieldToMain hands back
// and waits for the next Continue. While a side waits it releases the guest
// gate, like any blocking call.
//
// The coroutine thread runs with the guest thread pointer (gs_base) and guest
// thread index of the thread that continued it, so guest TLS, errno and
// pthread_self look the same as with Valve's single-thread implementation.
#include "rt.h"
#include "modules.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct Coroutine {
    uint32_t handle, function, argument;
    uint32_t caller_gs, caller_tid;   // thread that continued it last
    uint32_t own_gs, own_tid;         // the coroutine thread's own identity
    uint32_t stack_top;               // guest stack top of the coroutine thread
    pthread_t thread;
    int started, finished, cancelled;
    int turn;                         // 1: the coroutine runs, 0: its caller
    pthread_mutex_t lock;
    pthread_cond_t wake;
    struct Coroutine *next;
} Coroutine;

static pthread_mutex_t registry = PTHREAD_MUTEX_INITIALIZER;
static Coroutine *coroutines;
static uint32_t next_handle = 1;
static _Thread_local Coroutine *running;   // coroutine run by this host thread

static Coroutine *find(uint32_t handle) {
    pthread_mutex_lock(&registry);
    Coroutine *co = coroutines;
    while (co && co->handle != handle) co = co->next;
    pthread_mutex_unlock(&registry);
    return co;
}

static void unlink_free(Coroutine *co) {
    pthread_mutex_lock(&registry);
    Coroutine **link = &coroutines;
    while (*link && *link != co) link = &(*link)->next;
    if (*link) *link = co->next;
    pthread_mutex_unlock(&registry);
    pthread_mutex_destroy(&co->lock);
    pthread_cond_destroy(&co->wake);
    free(co);
}

// Gives the turn to `turn` and waits until it comes back (lock held).
static void hand_over(Coroutine *co, int turn) {
    co->turn = turn;
    pthread_cond_broadcast(&co->wake);
    while (co->turn == turn && !co->finished) pthread_cond_wait(&co->wake, &co->lock);
}

static void finish(Coroutine *co) {
    pthread_mutex_lock(&co->lock);
    co->finished = 1;
    co->turn = 0;
    pthread_cond_broadcast(&co->wake);
    pthread_mutex_unlock(&co->lock);
}

static void *coroutine_main(void *opaque) {
    Coroutine *co = opaque;
    CPU *c = rt_foreign_thread_attach();
    co->own_gs = c->gs_base; co->own_tid = c->tid; co->stack_top = c->esp;
    running = co;
    pthread_mutex_lock(&co->lock);
    while (co->turn != 1) pthread_cond_wait(&co->wake, &co->lock);
    int cancelled = co->cancelled;
    pthread_mutex_unlock(&co->lock);
    if (!cancelled) {
        rt_guest_enter();
        c->gs_base = co->caller_gs; c->tid = co->caller_tid;
        uint32_t argument = co->argument;
        rt_invoke(c, co->function, &argument, 1);
        c->gs_base = co->own_gs; c->tid = co->own_tid;
        rt_guest_leave();
    }
    running = NULL;
    rt_foreign_thread_detach();
    finish(co);
    return NULL;
}

static int start(Coroutine *co) {
    pthread_attr_t attr;
    if (pthread_attr_init(&attr)) return -1;
    int error = pthread_attr_setstacksize(&attr, 8 * 1024 * 1024);   // frames of recompiled code
    if (!error) error = pthread_attr_set_qos_class_np(&attr, QOS_CLASS_USER_INTERACTIVE, 0);
    if (!error) error = pthread_create(&co->thread, &attr, coroutine_main, co);
    pthread_attr_destroy(&attr);
    if (error) fprintf(stderr, "[coroutine] cannot start %u: error %d\n", co->handle, error);
    return error ? -1 : 0;
}

// HCoroutine Coroutine_Create(CoroutineFunc_t function, void *argument):
// nothing runs before the first Coroutine_Continue.
int rt_native_coroutine_create(CPU *c, uint32_t entry) {
    (void)entry;
    Coroutine *co = calloc(1, sizeof(*co));
    if (!co || pthread_mutex_init(&co->lock, NULL) || pthread_cond_init(&co->wake, NULL)) {
        fputs("[coroutine] out of memory\n", stderr);
        abort();
    }
    co->function = R32(c->esp + 4);
    co->argument = R32(c->esp + 8);
    pthread_mutex_lock(&registry);
    if (!next_handle) next_handle = 1;
    co->handle = next_handle++;
    co->next = coroutines; coroutines = co;
    pthread_mutex_unlock(&registry);
    c->eax = co->handle;
    rt_return(c);
    return 1;
}

// bool Coroutine_Continue(HCoroutine, const char *name): runs the coroutine
// until it yields (true) or returns (false, the handle is then released).
int rt_native_coroutine_continue(CPU *c, uint32_t entry) {
    (void)entry;
    Coroutine *co = find(R32(c->esp + 4));
    int alive = 0;
    if (co && !co->finished && co != running) {
        co->caller_gs = c->gs_base; co->caller_tid = c->tid;
        unsigned saved = rt_guest_suspend();
        pthread_mutex_lock(&co->lock);
        if (!co->started) {
            co->started = 1;
            if (start(co)) { co->started = 0; co->finished = 1; }
        }
        if (!co->finished) hand_over(co, 1);
        alive = !co->finished;
        pthread_mutex_unlock(&co->lock);
        if (!alive && co->started) pthread_join(co->thread, NULL);
        rt_guest_resume(saved);
        if (!alive) unlink_free(co);
    }
    c->eax = (uint32_t)alive;
    rt_return(c);
    return 1;
}

// void Coroutine_YieldToMain(void): outside a coroutine, nothing to do.
int rt_native_coroutine_yield(CPU *c, uint32_t entry) {
    (void)entry;
    Coroutine *co = running;
    if (co) {
        unsigned saved = rt_guest_suspend();
        pthread_mutex_lock(&co->lock);
        hand_over(co, 0);
        int cancelled = co->cancelled;
        pthread_mutex_unlock(&co->lock);
        if (cancelled) {
            // Like Valve's Cancel: the coroutine's frames are dropped, never resumed.
            c->gs_base = co->own_gs; c->tid = co->own_tid;
            running = NULL;
            rt_foreign_thread_detach();
            finish(co);
            pthread_exit(NULL);
        }
        rt_guest_resume(saved);
        c->gs_base = co->caller_gs; c->tid = co->caller_tid;
    }
    rt_return(c);
    return 1;
}

// void Coroutine_Cancel(HCoroutine)
int rt_native_coroutine_cancel(CPU *c, uint32_t entry) {
    (void)entry;
    Coroutine *co = find(R32(c->esp + 4));
    if (co && co != running) {
        unsigned saved = rt_guest_suspend();
        pthread_mutex_lock(&co->lock);
        if (co->started && !co->finished) {
            co->cancelled = 1;
            hand_over(co, 1);
            while (!co->finished) pthread_cond_wait(&co->wake, &co->lock);
        }
        pthread_mutex_unlock(&co->lock);
        if (co->started) pthread_join(co->thread, NULL);
        rt_guest_resume(saved);
        unlink_free(co);
    }
    rt_return(c);
    return 1;
}

// bool Coroutine_IsActive(void)
int rt_native_coroutine_is_active(CPU *c, uint32_t entry) {
    (void)entry;
    c->eax = running != NULL;
    rt_return(c);
    return 1;
}

// HCoroutine Coroutine_GetCurrentlyActive(void)
int rt_native_coroutine_current(CPU *c, uint32_t entry) {
    (void)entry;
    c->eax = running ? running->handle : 0;
    rt_return(c);
    return 1;
}

// size_t Coroutine_GetStackDepth(void): guest stack used by the coroutine.
int rt_native_coroutine_stack_depth(CPU *c, uint32_t entry) {
    (void)entry;
    c->eax = running && running->stack_top > c->esp ? running->stack_top - c->esp : 0;
    rt_return(c);
    return 1;
}

// void Coroutine_DebugBreak(HCoroutine): debugger hook, nothing to do.
int rt_native_coroutine_debug_break(CPU *c, uint32_t entry) {
    (void)entry;
    rt_return(c);
    return 1;
}
