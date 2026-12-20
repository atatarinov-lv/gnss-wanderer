#ifndef _nmea
#define _nmea

#include "models.h"

/*
 * Parser for NMEA-0183 sentences produced by u-blox GNSS receivers,
 * e.g. "$GPGLL,4717.112671,N,00833.914843,E,034138.00,A,D*7A".
 *
 * Every function below returns 0 on success and 1 on failure.
 */

/* Sentence type, identified by the three characters after the talker ID. */
typedef enum NMEA_MessageCode {
	GLL = 1,
	GGA = 2,
	RMC = 3,
} NMEA_MessageCode;

/* Maximum number of comma-separated words kept from a single sentence. */
#define MAX_WORDS 16

/* A sentence split on commas: words point into the original input buffer. */
typedef struct Sentence {
	char *words[MAX_WORDS];
	int len;
} Sentence;

/* Full pipeline: split the sentence, read the talker ID and message code,
 * then dispatch to the matching NMEA_parse_GLL/GGA/RMC parser. */
int NMEA_parse(char *in, GNSS_Data *out);

/* Splits a sentence on commas into at most MAX_WORDS words.
 * Empty input is not an error: it yields a sentence with len == 0. */
int NMEA_split_sentence(char *in, Sentence *out);

/* Returns a zeroed sentence. */
Sentence NMEA_create_sentence(void);

/* Sentence header: talker ID ("$GP..." = GPS, "$GL..." = GLONASS,
 * "$GN..." = combined GNSS). */
int NMEA_parse_system(char *word, GNSS_System *out);
int NMEA_get_message_code(char *word, NMEA_MessageCode *out);

/* Sentence parsers: fill the GNSS_Data fields carried by each type. */
int NMEA_parse_GLL(Sentence s, GNSS_Data *out);
int NMEA_parse_GGA(Sentence s, GNSS_Data *out);
int NMEA_parse_RMC(Sentence s, GNSS_Data *out);

/* Single-field parsers. */
int NMEA_parse_coordinate(char *word, float *out);
int NMEA_parse_time(char *word, float *out);
int NMEA_parse_knots(char *word, float *out);
int NMEA_parse_course(char *word, float *out);

/* XOR checksum over all bytes of a command, used to compose outgoing
 * sentences (e.g. "$PUBX,40,..." written to the receiver). */
int NMEA_checksum(const char *command);

#endif