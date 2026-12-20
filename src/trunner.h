#ifndef _trunner
#define _trunner

#include <pthread.h>

/*
 * Thin pthread wrapper for long-running loop functions of the shape
 * "void *loop(void *data)": TRunner_init stores the loop function,
 * TRunner_start runs it on its own thread, TRunner_stop cancels it.
 *
 * Every function returns 0 on success and 1 on failure. A NULL runner is
 * a no-op: start/stop/destroy return 0 without doing anything.
 *
 * Shutdown is pthread_cancel only — the thread is never joined — so loop
 * functions must not hold cleanup-sensitive state.
 */

/* What TRunner_init needs: the loop to run plus a name used in log messages. */
typedef struct TRunnerConfig {
	char *name;
	void *(*func)(void *data);
} TRunnerConfig;

/* A runner owning at most one thread. */
typedef struct TRunner {
	TRunnerConfig cfg;
	pthread_t thread; /* 0 means "no thread running"; calloc and stop set it */
} TRunner;

/* Allocates a runner for cfg.func; fails if cfg.func is NULL. */
int TRunner_init(TRunnerConfig cfg, TRunner **out);

/* Frees the runner; does not touch a running thread. NULL is a no-op. */
int TRunner_destroy(TRunner *r);

/* Runs cfg.func on a new thread with arg; fails if a thread is already
 * running. NULL is a no-op returning 0. */
int TRunner_start(TRunner *r, void *arg);

/* pthread_cancel's the running thread and marks it stopped; fails if no
 * thread is running. NULL is a no-op returning 0. */
int TRunner_stop(TRunner *r);

#endif
