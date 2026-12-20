#ifndef _ublox_ingress
#define _ublox_ingress

/*
 * Serial port wrapper for u-blox 8 series USB GNSS receivers.
 *
 * UBloxIngress_init opens the device in raw mode (fixed 9600 baud) and
 * configures which NMEA sentences the receiver emits via PUBX,40 commands
 * (UBloxIngress_write). UBloxIngress_read pulls raw bytes off the port
 * into the internal buffer for the NMEA parser.
 *
 * The int-returning functions follow the project convention: 0 on success,
 * 1 on failure. UBloxIngress_read returns the buffer or NULL.
 */

/* Size of the internal read buffer, in bytes. */
#define MAX_GNSS_READER_BUF_SIZE 1024

/* What UBloxIngress_init needs: the device path, e.g. "/dev/ttyACM0".
 * Only the pointer is stored, so the string must outlive the ingress. */
typedef struct UBloxIngressConfig {
	char *portname;
} UBloxIngressConfig;

/* An open serial port plus the buffer UBloxIngress_read fills. */
typedef struct UBloxIngress {
	UBloxIngressConfig cfg;
	int fd; /* serial port file descriptor */
	char buf[MAX_GNSS_READER_BUF_SIZE];
} UBloxIngress;

/* Opens cfg.portname in raw mode at 9600 baud, then configures the
 * receiver's sentence output. Fails if cfg.portname is NULL, the port
 * cannot be opened or configured, or setup fails. */
int UBloxIngress_init(UBloxIngressConfig cfg, UBloxIngress **out);

/* Closes the port and frees the ingress. NULL is a no-op. */
int UBloxIngress_destroy(UBloxIngress *ingress);

/* Reads raw bytes into the internal buffer and NUL-terminates the result.
 * Returns the buffer (valid until the next read), or NULL if the read
 * fails or returns 0 or 1 bytes (too short to be a sentence). */
char *UBloxIngress_read(UBloxIngress *ingress);

/* Writes cmd to the port framed as "$cmd*<checksum>\r\n", with the
 * checksum from NMEA_checksum. Fails if ingress or cmd is NULL, cmd is
 * empty, or cmd is 118 bytes or longer. */
int UBloxIngress_write(UBloxIngress *ingress, const char *cmd);

#endif
