/* kernel32's threads, events and critical sections for the Linux build (docs/linux.md 1.5), on
 * pthreads, with the semantics the game relies on:
 *
 * - CreateThread with CREATE_SUSPENDED, then SetThreadPriority and ResumeThread (bgproc_pc.c's
 *   loader, nusound.cpp's two workers). The thread waits for ResumeThread before calling its start
 *   routine. Priorities are accepted and ignored (an unprivileged Linux process can't raise them).
 *   A thread's handle is signalled when it returns.
 * - Events, auto-reset (bg_event, PCSoundMixEvent, the stream's notify event) and manual-reset (its
 *   command event), named or not. A named event that exists already is returned again with
 *   ERROR_ALREADY_EXISTS, as on Windows. WaitForSingleObject and WaitForMultipleObjects (any or all)
 *   take events and threads, with a time-out or INFINITE; an auto-reset event is reset by the wait it
 *   satisfies. All waits share one lock and condition variable: the game has four threads.
 * - Critical sections are recursive (Win32's are): a pthread mutex behind DebugInfo, made at
 *   InitializeCriticalSection, or at first use for a section nobody initialised.
 *
 * GetLastError is per thread, as on Windows.
 *
 * A test switch, off by default (wine2, docs/linux.md 1.20): BH_TEST_SETEVENT_WAIT=NAME makes SetEvent on the
 * named event NAME wait (up to 10 s) until a waiter has taken the signal and a thread waits on the event again,
 * that is, until the woken thread has done its work. With NAME=BGWorkToDo (bgproc_pc.c's bg_event) the loader
 * thread always finishes a posted download before bgPostRequest returns: the order that loses DownloadManager's
 * BGProc race every time, so a build without the race fix hangs at the next level change and a build with it
 * must not. Events nobody has ever waited on (the foreground load, multithreaded 0) are left alone. */
#include <windows.h>

#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#include "shim.h"

__thread DWORD bh_last_error;

/* The handle kinds of this file and file.c (shim.h). */
#define EVENT_MAGIC 0x45564e54u
#define THREAD_MAGIC 0x54485244u

typedef struct bh_event {
    struct bh_handle h;
    int manual;
    int signaled;
    int refs;
    unsigned consumed; /* signals taken by a wait (auto-reset) */
    int waiting;       /* threads blocked in a wait that includes this event */
    int ever_waited;
    char name[64];
    struct bh_event *next_named;
} bh_event;

typedef struct {
    struct bh_handle h;
    pthread_t thread;
    LPTHREAD_START_ROUTINE start;
    void *parameter;
    int suspended;
    int done;
    int closed;
    DWORD exit_code;
    DWORD id;
} bh_thread;

static pthread_mutex_t sync_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t sync_cond = PTHREAD_COND_INITIALIZER;
static bh_event *named_events;
static DWORD next_thread_id = 1;

static void deadline_after(struct timespec *ts, DWORD milliseconds) {
    clock_gettime(CLOCK_MONOTONIC, ts);
    ts->tv_sec += milliseconds / 1000;
    ts->tv_nsec += (long)(milliseconds % 1000) * 1000000L;
    if (ts->tv_nsec >= 1000000000L) {
        ts->tv_sec++;
        ts->tv_nsec -= 1000000000L;
    }
}

/* The condition variable waits on the monotonic clock, as the deadlines are. */
static void init_cond(void) {
    pthread_condattr_t attr;

    pthread_condattr_init(&attr);
    pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    pthread_cond_init(&sync_cond, &attr);
    pthread_condattr_destroy(&attr);
}

static pthread_once_t cond_once = PTHREAD_ONCE_INIT;

/* Threads */

static void *thread_main(void *arg) {
    bh_thread *t = arg;
    DWORD code;
    int free_it;

    pthread_mutex_lock(&sync_lock);
    while (t->suspended) {
        pthread_cond_wait(&sync_cond, &sync_lock);
    }
    pthread_mutex_unlock(&sync_lock);
    code = t->start(t->parameter);
    pthread_mutex_lock(&sync_lock);
    t->exit_code = code;
    t->done = 1;
    free_it = t->closed;
    pthread_cond_broadcast(&sync_cond);
    pthread_mutex_unlock(&sync_lock);
    if (free_it) {
        free(t);
    }
    return NULL;
}

HANDLE WINAPI CreateThread(LPSECURITY_ATTRIBUTES attributes, SIZE_T stack_size, LPTHREAD_START_ROUTINE start,
                           LPVOID parameter, DWORD flags, LPDWORD thread_id) {
    bh_thread *t = calloc(1, sizeof(*t));
    pthread_attr_t attr;
    int err;

    pthread_once(&cond_once, init_cond);
    if (t == NULL) {
        bh_last_error = ERROR_NOT_ENOUGH_MEMORY;
        return NULL;
    }
    t->h.kind = THREAD_MAGIC;
    t->start = start;
    t->parameter = parameter;
    t->suspended = (flags & CREATE_SUSPENDED) != 0;
    pthread_mutex_lock(&sync_lock);
    t->id = next_thread_id++;
    pthread_mutex_unlock(&sync_lock);
    /* Windows' stack_size is the committed size; the reserve is the exe's default (1 MB). glibc's
     * default (the stack rlimit, 8 MB) is at least that. */
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    err = pthread_create(&t->thread, &attr, thread_main, t);
    pthread_attr_destroy(&attr);
    if (err != 0) {
        bh_port_log("CreateThread(start %p): pthread_create failed: %s", (void *)start, strerror(err));
        free(t);
        bh_last_error = ERROR_NOT_ENOUGH_MEMORY;
        return NULL;
    }
    if (thread_id != NULL) {
        *thread_id = t->id;
    }
    bh_port_log("CreateThread(stack %lu, start %p, parameter %p%s) = thread %u", stack_size, (void *)start, parameter,
                t->suspended ? ", suspended" : "", t->id);
    return &t->h;
}

DWORD WINAPI ResumeThread(HANDLE handle) {
    bh_thread *t = (bh_thread *)handle;
    DWORD previous;

    if (t == NULL || t->h.kind != THREAD_MAGIC) {
        bh_last_error = ERROR_INVALID_HANDLE;
        return (DWORD)-1;
    }
    pthread_mutex_lock(&sync_lock);
    previous = (DWORD)t->suspended;
    t->suspended = 0;
    pthread_cond_broadcast(&sync_cond);
    pthread_mutex_unlock(&sync_lock);
    return previous;
}

BOOL WINAPI SetThreadPriority(HANDLE thread, int priority) {
    BH_STUB("(%p, %d) = TRUE (ignored)", thread, priority);
    return TRUE;
}

HANDLE WINAPI GetCurrentThread(void) {
    return BH_PSEUDO_THREAD;
}

/* Events */

HANDLE WINAPI CreateEventA(LPSECURITY_ATTRIBUTES attributes, BOOL manual_reset, BOOL initial_state, LPCSTR name) {
    bh_event *e;

    pthread_once(&cond_once, init_cond);
    pthread_mutex_lock(&sync_lock);
    if (name != NULL && *name != '\0') {
        for (e = named_events; e != NULL; e = e->next_named) {
            if (strcmp(e->name, name) == 0) {
                e->refs++;
                pthread_mutex_unlock(&sync_lock);
                bh_last_error = ERROR_ALREADY_EXISTS;
                return &e->h;
            }
        }
    }
    e = calloc(1, sizeof(*e));
    if (e == NULL) {
        pthread_mutex_unlock(&sync_lock);
        bh_last_error = ERROR_NOT_ENOUGH_MEMORY;
        return NULL;
    }
    e->h.kind = EVENT_MAGIC;
    e->manual = manual_reset != 0;
    e->signaled = initial_state != 0;
    e->refs = 1;
    if (name != NULL && *name != '\0') {
        snprintf(e->name, sizeof(e->name), "%s", name);
        e->next_named = named_events;
        named_events = e;
    }
    pthread_mutex_unlock(&sync_lock);
    bh_last_error = ERROR_SUCCESS;
    bh_port_log("CreateEventA(manual %d, initial %d, \"%s\") = %p", manual_reset, initial_state,
                name != NULL ? name : "", (void *)e);
    return &e->h;
}

static bh_event *as_event(HANDLE handle) {
    struct bh_handle *h = handle;

    return h != NULL && h != INVALID_HANDLE_VALUE && h->kind == EVENT_MAGIC ? (bh_event *)h : NULL;
}

/* BH_TEST_SETEVENT_WAIT (above): the event's name, or NULL when the switch is off. */
static const char *test_wait_name(void) {
    static int done;
    static const char *name;

    if (!done) {
        const char *v = getenv("BH_TEST_SETEVENT_WAIT");

        name = v != NULL && *v != '\0' ? v : NULL;
        done = 1;
        if (name != NULL) {
            fprintf(stderr, "sync: test switch BH_TEST_SETEVENT_WAIT: SetEvent(\"%s\") waits for its waiter's work\n",
                    name);
        }
    }
    return name;
}

BOOL WINAPI SetEvent(HANDLE handle) {
    bh_event *e = as_event(handle);
    const char *test = test_wait_name();

    if (e == NULL) {
        bh_last_error = ERROR_INVALID_HANDLE;
        return FALSE;
    }
    pthread_mutex_lock(&sync_lock);
    e->signaled = 1;
    pthread_cond_broadcast(&sync_cond);
    if (test != NULL && e->ever_waited && strcmp(e->name, test) == 0) {
        struct timespec deadline;
        unsigned consumed = e->consumed;

        deadline_after(&deadline, 10000);
        while (e->consumed == consumed || e->waiting == 0) {
            if (pthread_cond_timedwait(&sync_cond, &sync_lock, &deadline) == ETIMEDOUT) {
                fprintf(stderr, "sync: test switch: SetEvent(\"%s\"): no waiter came back in 10 s\n", test);
                break;
            }
        }
    }
    pthread_mutex_unlock(&sync_lock);
    return TRUE;
}

BOOL WINAPI ResetEvent(HANDLE handle) {
    bh_event *e = as_event(handle);

    if (e == NULL) {
        bh_last_error = ERROR_INVALID_HANDLE;
        return FALSE;
    }
    pthread_mutex_lock(&sync_lock);
    e->signaled = 0;
    pthread_mutex_unlock(&sync_lock);
    return TRUE;
}

/* Under sync_lock: whether the object is signalled; consume resets an auto-reset event. -1 for a
 * handle that can't be waited on. */
static int poll_object(HANDLE handle, int consume) {
    struct bh_handle *h = handle;

    if (h == NULL || h == INVALID_HANDLE_VALUE || h == BH_PSEUDO_THREAD || h == BH_PSEUDO_PROCESS) {
        return -1;
    }
    if (h->kind == EVENT_MAGIC) {
        bh_event *e = (bh_event *)h;

        if (!e->signaled) {
            return 0;
        }
        if (consume && !e->manual) {
            e->signaled = 0;
            e->consumed++;
        }
        return 1;
    }
    if (h->kind == THREAD_MAGIC) {
        return ((bh_thread *)h)->done;
    }
    /* The single-instance mutex (kernel32.c): never owned by another process. */
    if (h->kind == BH_MUTEX_MAGIC) {
        return 1;
    }
    return -1;
}

/* Under sync_lock: the events a wait blocks on (for the test switch's SetEvent, which is woken when a thread
 * starts waiting). */
static void mark_waiting(DWORD count, const HANDLE *handles, int d) {
    DWORD i;
    int any = 0;

    for (i = 0; i < count; i++) {
        bh_event *e = as_event(handles[i]);

        if (e != NULL) {
            e->waiting += d;
            e->ever_waited = 1;
            any = 1;
        }
    }
    if (any && d > 0 && test_wait_name() != NULL) {
        pthread_cond_broadcast(&sync_cond);
    }
}

DWORD WINAPI WaitForMultipleObjects(DWORD count, const HANDLE *handles, BOOL wait_all, DWORD milliseconds) {
    struct timespec deadline;
    DWORD i, result;

    pthread_once(&cond_once, init_cond);
    if (milliseconds != INFINITE) {
        deadline_after(&deadline, milliseconds);
    }
    pthread_mutex_lock(&sync_lock);
    for (;;) {
        DWORD ready = 0;
        int bad = 0;

        for (i = 0; i < count; i++) {
            int s = poll_object(handles[i], 0);

            if (s < 0) {
                bad = 1;
            } else if (s > 0) {
                ready++;
                if (!wait_all) {
                    break;
                }
            }
        }
        if (bad) {
            pthread_mutex_unlock(&sync_lock);
            bh_last_error = ERROR_INVALID_HANDLE;
            return WAIT_FAILED;
        }
        if (wait_all ? ready == count : ready > 0) {
            if (wait_all) {
                for (i = 0; i < count; i++) {
                    poll_object(handles[i], 1);
                }
                result = WAIT_OBJECT_0;
            } else {
                poll_object(handles[i], 1);
                result = WAIT_OBJECT_0 + i;
            }
            break;
        }
        if (milliseconds == 0) {
            result = WAIT_TIMEOUT;
            break;
        }
        mark_waiting(count, handles, 1);
        if (milliseconds == INFINITE) {
            pthread_cond_wait(&sync_cond, &sync_lock);
        } else if (pthread_cond_timedwait(&sync_cond, &sync_lock, &deadline) == ETIMEDOUT) {
            /* One more look, then the time-out. */
            milliseconds = 0;
        }
        mark_waiting(count, handles, -1);
    }
    pthread_mutex_unlock(&sync_lock);
    return result;
}

DWORD WINAPI WaitForSingleObject(HANDLE handle, DWORD milliseconds) {
    return WaitForMultipleObjects(1, &handle, FALSE, milliseconds);
}

/* Events and threads (file.c closes files). */
BOOL bh_close_sync(HANDLE handle) {
    struct bh_handle *h = handle;

    pthread_mutex_lock(&sync_lock);
    if (h->kind == EVENT_MAGIC) {
        bh_event *e = (bh_event *)h, **p;

        if (--e->refs > 0) {
            pthread_mutex_unlock(&sync_lock);
            return TRUE;
        }
        for (p = &named_events; *p != NULL; p = &(*p)->next_named) {
            if (*p == e) {
                *p = e->next_named;
                break;
            }
        }
        e->h.kind = 0;
        pthread_mutex_unlock(&sync_lock);
        free(e);
        return TRUE;
    }
    if (h->kind == THREAD_MAGIC) {
        bh_thread *t = (bh_thread *)h;

        /* The thread runs on; it frees itself when it returns. */
        if (t->done) {
            t->h.kind = 0;
            pthread_mutex_unlock(&sync_lock);
            free(t);
        } else {
            t->closed = 1;
            pthread_mutex_unlock(&sync_lock);
        }
        return TRUE;
    }
    pthread_mutex_unlock(&sync_lock);
    return FALSE;
}

/* Critical sections */

static pthread_mutex_t section_init_lock = PTHREAD_MUTEX_INITIALIZER;

static pthread_mutex_t *new_recursive_mutex(void) {
    pthread_mutex_t *m = malloc(sizeof(*m));
    pthread_mutexattr_t attr;

    if (m == NULL) {
        abort();
    }
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(m, &attr);
    pthread_mutexattr_destroy(&attr);
    return m;
}

void WINAPI InitializeCriticalSection(LPCRITICAL_SECTION section) {
    memset(section, 0, sizeof(*section));
    section->LockCount = -1;
    section->DebugInfo = new_recursive_mutex();
}

void WINAPI DeleteCriticalSection(LPCRITICAL_SECTION section) {
    pthread_mutex_t *m = section->DebugInfo;

    if (m != NULL) {
        pthread_mutex_destroy(m);
        free(m);
    }
    memset(section, 0, sizeof(*section));
}

static pthread_mutex_t *section_mutex(LPCRITICAL_SECTION section) {
    pthread_mutex_t *m = __atomic_load_n((pthread_mutex_t **)&section->DebugInfo, __ATOMIC_ACQUIRE);

    if (m == NULL) {
        pthread_mutex_lock(&section_init_lock);
        m = section->DebugInfo;
        if (m == NULL) {
            bh_port_log("EnterCriticalSection(%p): not initialised, made now", (void *)section);
            m = new_recursive_mutex();
            __atomic_store_n((pthread_mutex_t **)&section->DebugInfo, m, __ATOMIC_RELEASE);
        }
        pthread_mutex_unlock(&section_init_lock);
    }
    return m;
}

void WINAPI EnterCriticalSection(LPCRITICAL_SECTION section) {
    pthread_mutex_lock(section_mutex(section));
    section->RecursionCount++;
    section->OwningThread = (HANDLE)(ULONG_PTR)syscall(SYS_gettid);
}

void WINAPI LeaveCriticalSection(LPCRITICAL_SECTION section) {
    if (--section->RecursionCount == 0) {
        section->OwningThread = NULL;
    }
    pthread_mutex_unlock(section_mutex(section));
}

/* Sleep(0) gives up the rest of the time slice. */
void WINAPI Sleep(DWORD milliseconds) {
    struct timespec ts;

    if (milliseconds == 0) {
        sched_yield();
        return;
    }
    ts.tv_sec = milliseconds / 1000;
    ts.tv_nsec = (long)(milliseconds % 1000) * 1000000L;
    while (nanosleep(&ts, &ts) != 0 && errno == EINTR) {
    }
}
