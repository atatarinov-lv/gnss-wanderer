#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#include "dbg.h"
#include "nmea.h"
#include "ublox_ingress.h"
#include "ublox_msg.h"

/* Upper bound on the length of a command passed to UBloxIngress_write;
 * the framed sentence ("$cmd*<checksum>\r\n") must fit in a buffer of
 * this size. */
#define CMD_BUF_LEN 128

static int set_interface_attribs(int fd, int speed);
static int set_up_messages(UBloxIngress *ingress);

/* Opens the port, sets raw 9600-baud line attributes, and configures the
 * receiver's sentence output. cfg.portname is required. */
int UBloxIngress_init(UBloxIngressConfig cfg, UBloxIngress **out)
{
	UBloxIngress *raw = NULL;

	check(cfg.portname != NULL, "portname is NULL");

	raw = calloc(1, sizeof(UBloxIngress));
	check_mem(raw);

	/* O_NOCTTY: never become the controlling terminal.
	 * O_SYNC: writes go straight to the device, unbuffered. */
	raw->fd = open(cfg.portname, O_RDWR | O_NOCTTY | O_SYNC);
	check(raw->fd > 0, "error opening: %s", cfg.portname);
	log_info("port opened");

	check(set_interface_attribs(raw->fd, B9600) == 0, "failed to set attribs");
	log_info("attribs set up");

	check(set_up_messages(raw) == 0, "failed to set up messages");
	log_info("messages set up");

	*out = raw;

	return 0;

error:
	if (raw != NULL) {
		free(raw);
	}

	return 1;
}

/* Closes the port and frees the ingress; NULL is a no-op. */
int UBloxIngress_destroy(UBloxIngress *ingress)
{
	if (ingress == NULL) {
		return 0;
	}

	check(close(ingress->fd) == 0, "failed to close fd");
	log_info("port closed");

	free(ingress);
	log_info("ingress destroyed");

	return 0;

error:
	return 1;
}

/* Reads raw bytes into the internal buffer; returns the buffer (valid
 * until the next read) or NULL on a failed read or a read of 0-1 bytes. */
char *UBloxIngress_read(UBloxIngress *ingress)
{
	check(ingress != NULL, "ingress is NULL");

	int n = read(ingress->fd, ingress->buf, sizeof(ingress->buf) - 1);

	if (n > 1) {
		ingress->buf[n] = 0;
		return ingress->buf;
	}

error:
	return NULL;
}

/* Writes cmd framed as "$cmd*<checksum>\r\n"; fails if ingress or cmd is
 * NULL, cmd is empty, or cmd is too long to fit the framed sentence. */
int UBloxIngress_write(UBloxIngress *ingress, const char *cmd)
{
	check(ingress != NULL, "ingress is NULL");
	check(cmd != NULL, "command is NULL");

	int size = strlen(cmd);
	check(size > 0, "command is empty");
	check(size < CMD_BUF_LEN - 10, "command is too long: %d bytes max", CMD_BUF_LEN - 10);

	char real_command[CMD_BUF_LEN];

	sprintf(real_command, "$%s*%X\r\n", cmd, NMEA_checksum(cmd));

	check(write(ingress->fd, real_command, strlen(real_command)) != -1, "failed to write an ublox command");

	return 0;

error:
	return 1;
}

/* Puts the port in raw mode: bytes pass through untouched, no line
 * editing, no signal characters, fixed speed. */
static int set_interface_attribs(int fd, int speed)
{
	struct termios tty;
	check(tcgetattr(fd, &tty) == 0, "error from tcgetattr");

	/* Raw input: no break/parity handling, no character translation,
	 * no flow control. */
	log_info("tty: initial c_iflag: %u", tty.c_iflag);
	tty.c_iflag &= ~IGNBRK;
	tty.c_iflag &= ~BRKINT;
	tty.c_iflag &= ~IGNPAR;
	tty.c_iflag &= ~PARMRK;
	tty.c_iflag &= ~INPCK;
	tty.c_iflag &= ~ISTRIP;
	tty.c_iflag &= ~INLCR;
	tty.c_iflag &= ~IGNCR;
	tty.c_iflag &= ~ICRNL;
	tty.c_iflag &= ~(IXON | IXOFF | IXANY);

	#ifdef _LINUX
	tty.c_iflag &= ~IUCLC;
	#endif

	tty.c_iflag &= ~IMAXBEL;
	log_info("tty: tuned c_iflag: %u", tty.c_iflag);

	/* Raw output: send bytes as-is, no post-processing. */
	log_info("tty: initial c_oflag: %u", tty.c_oflag);
	tty.c_oflag &= ~OPOST;
	log_info("tty: tuned c_oflag: %u", tty.c_oflag);

	/* No canonical mode (line buffering) and no signal characters. */
	log_info("tty: initial c_lflag: %u", tty.c_lflag);
	tty.c_lflag &= ~ISIG;
	tty.c_lflag &= ~ICANON;
	log_info("tty: tuned c_lflag: %u", tty.c_lflag);

	cfsetospeed(&tty, speed);
	cfsetispeed(&tty, speed);

	log_info("tty speed set to %d", speed);

	check(tcsetattr(fd, TCSANOW, &tty) == 0, "error from tcsetattr");

	return 0;

error:
	return 1;
}

/* Disables the receiver's PUBX sentence output (see ublox_msg.h) so the
 * port only carries what the pipeline needs. */
static int set_up_messages(UBloxIngress *ingress)
{
	const char *cmds[] = {
		ublox_disable_GSA,
		ublox_disable_GSV,
		ublox_disable_VTG,
		ublox_disable_ZDA,
		ublox_disable_TXT,
		ublox_disable_GLL,
		ublox_disable_GGA,
	};

	for (unsigned long i = 0; i < sizeof(cmds) / sizeof(cmds[0]); i++) {
		const char *cmd = cmds[i];
		log_info("command: %s", cmd);
		check(UBloxIngress_write(ingress, cmd) == 0, "failed to write cmd: #%s", cmds[i]);
	}

	return 0;

error:
	return 1;
}
