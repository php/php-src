/*
   +----------------------------------------------------------------------+
   | Copyright © The PHP Group and Contributors.                          |
   +----------------------------------------------------------------------+
   | This source file is subject to the Modified BSD License that is      |
   | bundled with this package in the file LICENSE, and is available      |
   | through the World Wide Web at <https://www.php.net/license/>.        |
   |                                                                      |
   | SPDX-License-Identifier: BSD-3-Clause                                |
   +----------------------------------------------------------------------+
   | Author: Kévin Dunglas <kevin@dunglas.dev>                            |
   +----------------------------------------------------------------------+
 */

#ifdef ZEND_MAX_EXECUTION_TIMERS

#include <stdio.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <sys/syscall.h>
#include <sys/types.h>
# ifdef __FreeBSD__
# include <pthread_np.h>
# endif

#include "zend.h"
#include "zend_globals.h"
#include "zend_portability.h"

#if defined(__linux__) && defined(ZTS)
# include "TSRM/TSRM_atexit.h"
#endif

#if __has_feature(memory_sanitizer)
# include <sanitizer/msan_interface.h>
#endif

// Musl Libc defines this macro, glibc does not
// According to "man 2 timer_create" this field should always be available, but it's not: https://sourceware.org/bugzilla/show_bug.cgi?id=27417
# ifndef sigev_notify_thread_id
# define sigev_notify_thread_id _sigev_un._tid
# endif

// FreeBSD doesn't support CLOCK_BOOTTIME
# ifdef __FreeBSD__
# define ZEND_MAX_EXECUTION_TIMERS_CLOCK CLOCK_MONOTONIC
# else
# define ZEND_MAX_EXECUTION_TIMERS_CLOCK CLOCK_BOOTTIME
# endif

typedef enum {
	ZEND_TIMER_INACTIVE,
	ZEND_TIMER_DISARMED,
	ZEND_TIMER_ARMED,
} zend_timer_state;

typedef struct {
	timer_t handle;
	pid_t pid;
	_Atomic(zend_timer_state) state;
	bool reusable;
} zend_execution_timer;

static const struct itimerspec disarmed = {0};
ZEND_TLS zend_execution_timer local_timer;
#ifdef ZTS
ZEND_TLS _Atomic(zend_execution_timer *) request_timer;
#endif

static void timer_dtor(void *ptr)
{
	zend_execution_timer *timer = ptr;
#ifdef ZTS
	if (atomic_load_explicit(&request_timer, memory_order_relaxed) == timer) {
		atomic_store_explicit(&request_timer, NULL, memory_order_relaxed);
	}
#endif
	atomic_store_explicit(&timer->state, ZEND_TIMER_INACTIVE, memory_order_relaxed);
	if (timer->pid && timer->pid == getpid()) {
		timer_delete(timer->handle);
	}
	timer->pid = 0;
}

#ifdef ZTS
static ts_rsrc_id timer_id;

static void timer_ctor(void *ptr)
{
	zend_execution_timer *timer = ptr;
	timer->pid = 0;
	atomic_init(&timer->state, ZEND_TIMER_INACTIVE);
	timer->reusable = false;
}
#endif

void zend_max_execution_timer_module_startup(void)
{
#ifdef ZTS
	ts_allocate_id(&timer_id, sizeof(zend_execution_timer), timer_ctor, timer_dtor);
#endif
}

static zend_always_inline zend_execution_timer *timer_owner(void)
{
#ifdef ZTS
	if (timer_id && TSRMLS_CACHE && !local_timer.pid) {
		return TSRMG_BULK_STATIC(timer_id, zend_execution_timer *);
	}
#endif
	return &local_timer;
}

static zend_always_inline zend_execution_timer *current_timer(void)
{
#ifdef ZTS
	zend_execution_timer *timer = atomic_load_explicit(&request_timer, memory_order_relaxed);
	if (EXPECTED(timer != NULL)) {
		return timer;
	}
#endif
	return timer_owner();
}

void zend_max_execution_timer_module_shutdown(void)
{
#ifdef ZTS
	if (timer_id) {
		ts_free_id(timer_id);
		timer_id = 0;
	}
#endif
	timer_dtor(&local_timer);
}

static void init_timer(zend_execution_timer *timer) /* {{{ */
{
	pid_t pid = getpid();

	if (timer->pid == pid) {
		if (atomic_load_explicit(&timer->state, memory_order_relaxed) == ZEND_TIMER_INACTIVE) {
			atomic_store_explicit(&timer->state, ZEND_TIMER_DISARMED, memory_order_relaxed);
		}
		return;
	}

	struct sigevent sev;
	sev.sigev_notify = SIGEV_THREAD_ID;
	sev.sigev_value.sival_ptr = &EG(timed_out);
	sev.sigev_signo = SIGRTMIN;
# ifdef __FreeBSD__
	sev.sigev_notify_thread_id = pthread_getthreadid_np();
# else
	sev.sigev_notify_thread_id = (pid_t) syscall(SYS_gettid);
# endif

#if __has_feature(memory_sanitizer)
	/* MSan does not intercept timer_create() */
	__msan_unpoison(&timer->handle,
					sizeof(timer->handle));
#endif

	// Measure wall time instead of CPU time as originally planned now that it is possible https://github.com/php/php-src/pull/6504#issuecomment-1370303727
	if (timer_create(ZEND_MAX_EXECUTION_TIMERS_CLOCK, &sev, &timer->handle) != 0) {
		zend_strerror_noreturn(E_ERROR, errno, "Could not create timer");
	}

	timer->pid = pid;
#ifdef ZTS
	timer->reusable = false;
#endif
	atomic_store_explicit(&timer->state, ZEND_TIMER_DISARMED, memory_order_relaxed);
# ifdef MAX_EXECUTION_TIMERS_DEBUG
	fprintf(stderr, "Timer %#jx created on thread %d\n", (uintmax_t) timer->handle, sev.sigev_notify_thread_id);
# endif
}
/* }}} */

ZEND_API void zend_max_execution_timer_init(void)
{
	init_timer(current_timer());
}

void zend_max_execution_timer_request_startup(void)
{
	zend_execution_timer *timer = timer_owner();
#ifdef ZTS
	atomic_store_explicit(&request_timer, timer, memory_order_relaxed);
#endif
	init_timer(timer);
}

void zend_max_execution_timer_settime(zend_long seconds) /* {{{ }*/
{
	zend_execution_timer *timer = current_timer();
	zend_timer_state state = atomic_load_explicit(&timer->state, memory_order_relaxed);
	if (state == ZEND_TIMER_INACTIVE) {
		return;
	}

	// Prevent EINVAL error
	if (seconds < 0 || seconds > 999999999) {
		seconds = 0;
	}
	struct itimerspec deadline;
	const struct itimerspec *value = &disarmed;
	if (seconds) {
		deadline = (struct itimerspec) { .it_value.tv_sec = seconds };
		value = &deadline;
	} else if (state == ZEND_TIMER_DISARMED) {
		return;
	}

# ifdef MAX_EXECUTION_TIMERS_DEBUG
	fprintf(stderr, "Setting timer %#jx on thread %d (%ld seconds)...\n", (uintmax_t) timer->handle, (pid_t) syscall(SYS_gettid), seconds);
# endif

	/* A timeout signal can rearm the timer before timer_settime() returns. */
	atomic_store_explicit(&timer->state, seconds ? ZEND_TIMER_ARMED : ZEND_TIMER_DISARMED, memory_order_relaxed);
	int ret = timer_settime(timer->handle, 0, value, NULL);
	if (seconds || ret != 0) {
		atomic_store_explicit(&timer->state, ZEND_TIMER_ARMED, memory_order_relaxed);
	}
	if (ret != 0) {
		int error = errno;
		if (seconds) {
			zend_max_execution_timer_settime(0);
		}
		zend_strerror_noreturn(E_ERROR, error, "Could not set timer");
	}
}
/* }}} */

static ZEND_COLD zend_never_inline void finish_timer(zend_execution_timer *timer, zend_timer_state state)
{
	/* Don't try to delete a timer created before a call to fork() */
	if (timer->pid != getpid()) {
		return;
	}
#ifdef __linux__
# ifdef ZTS
	if (!timer->reusable) {
		timer->reusable = timer != &local_timer && tsrm_atexit_is_registered();
	}
# endif
	if ((!USING_ZTS || timer->reusable) && (state == ZEND_TIMER_DISARMED ||
			timer_settime(timer->handle, 0, &disarmed, NULL) == 0)) {
		return;
	}
#endif

	timer->pid = 0;
	if (timer_delete(timer->handle) != 0) {
		zend_strerror_noreturn(E_ERROR, errno, "Could not delete timer");
	}
}

void zend_max_execution_timer_shutdown(void) /* {{{ */
{
	zend_execution_timer *timer = current_timer();
	/* Capture any rearm by the NTS signal handler and prevent subsequent ones. */
	zend_timer_state state = atomic_exchange_explicit(&timer->state, ZEND_TIMER_INACTIVE, memory_order_relaxed);
#ifdef ZTS
	atomic_store_explicit(&request_timer, NULL, memory_order_relaxed);
#endif
	if (state == ZEND_TIMER_INACTIVE) {
		return;
	}
#ifdef __linux__
	if ((!USING_ZTS || timer->reusable) && state == ZEND_TIMER_DISARMED) {
		return;
	}
#endif
	finish_timer(timer, state);
}
/* }}} */

#endif
