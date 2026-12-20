#ifndef _models
#define _models

#include <time.h>
#include <sys/time.h>

/*
 * Core GNSS data model shared by the whole pipeline: NMEA parsing fills
 * GNSS_Data, validate_gnss_data checks it, mixer consumes it.
 */

/* Satellite system the position fix came from. */
typedef enum GNSS_System {
	COMBINATION = 1,
	GPS = 2,
	GLONASS = 3
} GNSS_System;

/* One GNSS position fix.
 *
 * UTCTime is seconds since midnight UTC; its fractional part holds
 * hundredths of a second (e.g. .47 = 470 ms, resolution 0.01 s). */
typedef struct GNSS_Data {
	GNSS_System System;
	float UTCTime; /* seconds since midnight UTC */
	float Lat;     /* latitude, decimal degrees */
	float Long;    /* longitude, decimal degrees */
	float Speed;   /* km/h */
	float Course;  /* course over ground, degrees */
} GNSS_Data;

/* Returns 0 when the data is valid, otherwise an E_DATA_* error code. */
int validate_gnss_data(GNSS_Data data);

/* Error codes returned by validate_gnss_data. */
#define E_DATA_UNKNOWN_SYSTEM 1
#define E_DATA_INVALID_TIME 2
#define E_DATA_INVALID_LONGITUDE 3
#define E_DATA_INVALID_LATITUDE 4

/* Returns the time of day of `toConvert` (or the current time when NULL) as
 * seconds since midnight UTC, with hundredths of a second. -1 on failure. */
float get_unix_seconds_without_date(struct timeval *toConvert);

#endif