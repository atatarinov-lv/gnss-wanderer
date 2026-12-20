/*
 * GNSSPump: the producer stage of the pipeline. It pulls one raw sentence
 * at a time from a source callback (cfg.pump), parses it with cfg.parse,
 * and publishes each parsed fix into currentData, which the consumer side
 * (mixer, GNSSPump_get_current) reads.
 *
 * currentData is _Atomic and shared across threads; the pump loop stores
 * into it and consumers load from it, both with relaxed ordering — they
 * only need the latest fix, not any particular ordering.
 */

#include <stdlib.h>
#include <stdatomic.h>
#include <unistd.h>

#include "gnss_pump.h"
#include "dbg.h"
#include "models.h"

/* Allocates and configures a pump. readIntervalMs must be at least
 * MIN_GNSS_PUMPING_INTERVAL_MS; the parse and pump callbacks are required. */
int GNSSPump_init(GNSSPumpConfig cfg, GNSSPump **out)
{
	GNSSPump *raw = NULL;

	check(cfg.readIntervalMs >= MIN_GNSS_PUMPING_INTERVAL_MS, "readIntervalMs must be >= %d", MIN_GNSS_PUMPING_INTERVAL_MS);

	check(cfg.parse != NULL, "function parse must be set up");
	check(cfg.pump != NULL, "function pump must be set up");

	raw = calloc(1, sizeof(GNSSPump));
	check_mem(raw);

	/* calloc zeroes currentData, so get_current returns a zeroed fix
	 * until the first parse succeeds. */
	raw->cfg = cfg;

	log_info("GNSSPump initialized");

	*out = raw;

	return 0;

error:
	if (raw != NULL) {
		free(raw);
	}

	return 1;
}

/* Frees the pump; NULL is a no-op. The pump thread is NOT stopped here —
 * callers must stop the TRunner running GNSSPump_pump first, otherwise
 * the thread keeps using freed memory. */
int GNSSPump_destroy(GNSSPump *p)
{
	if (p == NULL) {
		return 0;
	}

	free(p);

	log_info("GNSSPump destroyed");

	return 0;
}

/* Pump loop for TRunner: runs forever until the thread is cancelled.
 * Each iteration waits readIntervalMs, pulls one raw sentence, parses it,
 * and stores the result. usleep is a cancellation point, so pthread_cancel
 * lands between sentences. */
void *GNSSPump_pump(void *data)
{
	GNSSPump *p = (GNSSPump *) data;

	char *rawData = NULL;
	GNSS_Data parsed;

	while (1) {
		/* readIntervalMs is in milliseconds; usleep wants microseconds. */
		usleep(p->cfg.readIntervalMs * 1000);

		/* cfg.pump fills rawData with the next raw sentence; the pointer
		 * stays valid until the next pump call (it aliases the source's
		 * buffer, e.g. UBloxIngress_read). */
		if (p->cfg.pump(&rawData) != 0) {
			log_err("failed to pump data");
			continue;
		}

		if (p->cfg.parse(rawData, &parsed) != 0) {
			log_err("failed to parse data");
			continue;
		}

		atomic_store_explicit(&p->currentData, parsed, memory_order_relaxed);
	}
}

/* Returns the most recent parsed fix (a zeroed struct if none yet).
 * Relaxed load: consumers only need the latest value. */
GNSS_Data GNSSPump_get_current(GNSSPump *p)
{
	return atomic_load_explicit(&p->currentData, memory_order_relaxed);
}
