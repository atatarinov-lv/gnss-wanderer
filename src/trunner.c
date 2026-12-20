#include <stdlib.h>

#include "dbg.h"
#include "trunner.h"

/* Allocates and configures a runner; cfg.func is required. */
int TRunner_init(TRunnerConfig cfg, TRunner **out)
{
	TRunner *raw = NULL;

	check(cfg.func != NULL, "func must be set up");

	raw = calloc(1, sizeof(TRunner));
	check_mem(raw);

	raw->cfg = cfg;

	log_info("TRunner: %s: initialized", cfg.name);

	*out = raw;

	return 0;

error:
	if (raw != NULL) {
		free(raw);
	}

	return 1;
}

/* Frees the runner; a running thread is not touched. NULL is a no-op. */
int TRunner_destroy(TRunner *r)
{
	if (r == NULL) {
		return 0;
	}

	/* Copy the name before freeing: it is only needed for logging. */
	TRunnerConfig cfg = r->cfg;

	free(r);

	log_info("TRunner: %s: destroyed", cfg.name);

	return 0;
}

/* Runs cfg.func on a new thread with arg; fails if one is already running. */
int TRunner_start(TRunner *r, void *arg)
{
	if (r == NULL) {
		return 0;
	}

	check(r->thread == 0, "TRunner: %s: thread already running", r->cfg.name);

	int rc = pthread_create(&r->thread, NULL, r->cfg.func, arg);
	check(rc == 0, "TRunner: %s: failed to create a thread: rc: %d", r->cfg.name, rc);

	return 0;

error:
	return 1;
}

/* Cancels the running thread; fails if none is running. Cancel-only (no
 * join), so loops must not hold cleanup-sensitive state. */
int TRunner_stop(TRunner *r)
{
	if (r == NULL) {
		return 0;
	}

	check(r->thread != 0, "TRunner: %s: thread is not running", r->cfg.name);
	check(pthread_cancel(r->thread) == 0, "TRunner: %s: failed to cancel thread", r->cfg.name);

	r->thread = 0;

	return 0;

error:
	return 1;
}
