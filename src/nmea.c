#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "dbg.h"
#include "models.h"
#include "nmea.h"

/* Talker IDs: the first two characters after '$'. */
#define GPS_ID "GP"
#define GLONASS_ID "GL"
#define GNSS_COMBINATION_ID "GN"

/* Message IDs: the three characters after the talker ID. */
#define GGL_ID "GLL"
#define GGA_ID "GGA"
#define RMC_ID "RMC"

/* Speed conversion factor: knots to km/h. */
#define KM_PER_KNOT 1.852

int NMEA_parse(char *in, GNSS_Data *out) {
	check(in != NULL, "in is NULL");
	check(out != NULL, "out is NULL");
	debugVV("input: \"%s\"", in);

	Sentence s = NMEA_create_sentence();

	check(NMEA_split_sentence(in, &s) == 0, "could not split sentence");
	check(s.len > 0, "no words at all");
	check(NMEA_parse_system(s.words[0], &out->System) == 0, "could not parse system");

	NMEA_MessageCode messageCode;
	check(NMEA_get_message_code(s.words[0], &messageCode) == 0, "could not get message code");

	switch (messageCode) {
	case GLL:
		check(NMEA_parse_GLL(s, out) == 0, "failed to parse GLL")
		break;
	case GGA:
		check(NMEA_parse_GGA(s, out) == 0, "failed to parse GGA")
		break;
	case RMC:
		check(NMEA_parse_RMC(s, out) == 0, "failed to parse RMC")
		break;
	default:
		sentinel("unknown message code");
	}

	return 0;

error:
	return 1;
}

Sentence NMEA_create_sentence(void) {
	Sentence out;
	memset(&out, 0, sizeof(Sentence));
	return out;
}

int NMEA_split_sentence(char *in, Sentence *out) {
	check(in != NULL, "in is NULL");
	check(out != NULL, "out is NULL");

	if (strlen(in) == 0) {
		debugVV("in is empty");
		return 0;
	}

	debugVV("input: \"%s\"", in);

	unsigned int i = 0;
	char *word = NULL;

	while ((word = strsep(&in, ",")) != NULL && i < MAX_WORDS) {
		debugVV("word: #%d: \"%s\"", i, word);
		out->words[i] = word;
		out->len++;
		i++;
	}

	return 0;

error:
	return 1;
}

int NMEA_parse_system(char *word, GNSS_System *out) {
	check(word != NULL, "word is NULL");
	check(out != NULL, "out is NULL");
	check(strlen(word) >= 3, "insufficient length: \"%s\"", word);
	check(word[0] == '$', "corrupted input: \"%s\"", word);

	debugVV("input: \"%s\"", word);

	if (strncmp(word + 1, GPS_ID, 2) == 0) {
		*out = GPS;
		return 0;
	}
	if (strncmp(word + 1, GLONASS_ID, 2) == 0) {
		*out = GLONASS;
		return 0;
	}
	if (strncmp(word + 1, GNSS_COMBINATION_ID, 2) == 0) {
		*out = COMBINATION;
		return 0;
	}

error:
	return 1;
}

int NMEA_get_message_code(char *word, NMEA_MessageCode *out) {
	check(word != NULL, "word is NULL");
	check(out != NULL, "out is NULL");
	check(strlen(word) >= 6, "insufficient length: \"%s\"", word);
	check(word[0] == '$', "corrupted input: \"%s\"", word);

	debugVV("input: \"%s\"", word);

	if (strncmp(word + 3, GGL_ID, 2) == 0) {
		*out = GLL;
		return 0;
	}
	if (strncmp(word + 3, GGA_ID, 2) == 0) {
		*out = GGA;
		return 0;
	}
	if (strncmp(word + 3, RMC_ID, 2) == 0) {
		*out = RMC;
		return 0;
	}

error:
	return 1;
}

/* GLL - latitude/longitude with the time of the position fix.
 * Layout: $TTGLL,lat,N/S,lon,E/W,time,status,mode*cs
 * (status must be 'A' = data valid). */
int NMEA_parse_GLL(Sentence s, GNSS_Data *out) {
	check(s.len >= 7, "not enough words: %d", s.len);
	check(out != NULL, "out is NULL");
	check(strlen(s.words[6]) == 1, "field status is too long: \"%s\"", s.words[6]);
	check(s.words[6][0] == 'A', "invalid status: \"%s\"", s.words[6])

	check(NMEA_parse_coordinate(s.words[1], &out->Lat) == 0, "could not parse latitude");
	check(NMEA_parse_coordinate(s.words[3], &out->Long) == 0, "could not parse longitude");
	check(NMEA_parse_time(s.words[5], &out->UTCTimeMs) == 0, "could not parse time");

	return 0;

error:
	return 1;
}

/* GGA - position fix with the GPS quality indicator.
 * Layout: $TTGGA,time,lat,N/S,lon,E/W,quality,...*cs
 * (quality must be '1' = GPS fix or '2' = DGPS fix). */
int NMEA_parse_GGA(Sentence s, GNSS_Data *out) {
	check(s.len >= 7, "not enough words: %d", s.len);
	check(out != NULL, "out is NULL");
	check(strlen(s.words[6]) == 1, "field quality is too long: \"%s\"", s.words[6]);
	check(s.words[6][0] == '1' || s.words[6][0] == '2', "invalid quality: \"%s\"", s.words[6])

	check(NMEA_parse_time(s.words[1], &out->UTCTimeMs) == 0, "could not parse time");
	check(NMEA_parse_coordinate(s.words[2], &out->Lat) == 0, "could not parse latitude");
	check(NMEA_parse_coordinate(s.words[4], &out->Long) == 0, "could not parse longitude");

	return 0;

error:
	return 1;
}

/* RMC - recommended minimum sentence: time, position, speed and course.
 * Layout: $TTRMC,time,status,lat,N/S,lon,E/W,speed,course,date,...*cs
 * (status must be 'A' = data valid). */
int NMEA_parse_RMC(Sentence s, GNSS_Data *out) {
	check(s.len >= 9, "not enough words: %d", s.len);
	check(out != NULL, "out is NULL");
	check(strlen(s.words[2]) == 1, "field status is too long: \"%s\"", s.words[2]);
	check(s.words[2][0] == 'A', "invalid status: \"%s\"", s.words[2])

	check(NMEA_parse_time(s.words[1], &out->UTCTimeMs) == 0, "could not parse time");
	check(NMEA_parse_coordinate(s.words[3], &out->Lat) == 0, "could not parse latitude");
	check(NMEA_parse_coordinate(s.words[5], &out->Long) == 0, "could not parse longitude");
	check(NMEA_parse_knots(s.words[7], &out->Speed) == 0, "could not parse speed");
	check(NMEA_parse_course(s.words[8], &out->Course) == 0, "could not parse course");

	return 0;

error:
	return 1;
}

/* Parses a coordinate in "ddmm.mmmm" form into decimal degrees. */
int NMEA_parse_coordinate(char *word, float *out) {
	check(word != NULL, "word is NULL");
	check(out != NULL, "out is NULL");

	float raw = strtof(word, NULL);
	check(raw != 0, "invalid coordinate: \"%s\"", word)

	debugVV("parsed coordinate: %f", raw);

	float degrees = (int)(raw / 100);
	debugVV("degrees: %f", degrees);

	float minutes = raw - degrees * 100;
	debugVV("minutes: %f", minutes);

	*out = degrees + minutes / 60;
	debugVV("decimal degrees: %f", *out);

	return 0;

error:
	return 1;
}

/* Parses a UTC time in "HHMMSS.ss" form into seconds since midnight. */
int NMEA_parse_time(char *word, float *out) {
	check(word != NULL, "word is NULL");
	check(out != NULL, "out is NULL");

	debugVV("word: \"%s\"", word);

	float raw = strtof(word, NULL);
	check(raw != 0, "invalid time: \"%s\"", word);
	debugVV("parsed time: %.2f", raw);

	float hours = (int)(raw / 10000);
	float minutes = (int)(raw / 100 - hours * 100);
	float seconds = (int)(raw - hours * 10000 - minutes * 100);
	float milliseconds = roundf((raw - (int)raw) * 100) / 100;

	debugVV("hours: %.0f", hours);
	debugVV("minutes: %.0f", minutes);
	debugVV("seconds: %.0f", seconds);
	debugVV("milliseconds: %.2f", milliseconds);

	*out = hours * 60 * 60 + minutes * 60 + seconds + milliseconds;
	debugVV("seconds since midnight: %.2f", *out);

	return 0;

error:
	return 1;
}

/* Parses a speed in knots into km/h. */
int NMEA_parse_knots(char *word, float *out) {
	check(word != NULL, "word is NULL");
	check(out != NULL, "out is NULL");

	debugVV("word: \"%s\"", word);

	float raw = strtof(word, NULL);
	debugVV("parsed knots: %.2f", raw);

	*out = raw * KM_PER_KNOT;

	return 0;

error:
	return 1;
}

/* Parses a course over ground in degrees. */
int NMEA_parse_course(char *word, float *out) {
	check(word != NULL, "word is NULL");
	check(out != NULL, "out is NULL");

	debugVV("word: \"%s\"", word);

	float raw = strtof(word, NULL);
	debugVV("parsed course: %.2f", raw);

	*out = raw;

	return 0;

error:
	return 1;
}

/* XOR checksum over all bytes of a command; used when composing outgoing
 * sentences (e.g. the PUBX,40 commands written to the receiver). */
int NMEA_checksum(const char *command) {
	int sum = 0;

	for (const char *symb = command; *symb != '\0'; symb++) {
		sum = sum ^ *symb;
	}

	return sum;
}