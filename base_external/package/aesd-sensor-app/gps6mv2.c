/*
 * gps6mv2.c
 *
 * Simple source file for GY-GPS6MV2 (u-blox NEO-6M) NMEA reading over Linux UART.
 *
 * Created on: November 28, 2026
 * Author: Ruben Reyes Moreno
 */

#include "gps6mv2.h"
#include <termios.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ERR (-1)
#define NMEA_MAX_LEN 128
#define MAX_LINES_PER_READ 16

static int uart_fd = -1;
static struct termios orig_termios;
static struct gps_data current_data = {0};
static bool gps_initialized = false;

/**
 * @brief Verifies the NMEA *XX XOR checksum of a complete sentence.
 */
static bool verify_nmea_checksum(const char *sentence) {
    if (!sentence || sentence[0] != '$') {
        return false;
    }

    const char *asterisk = strchr(sentence, '*');
    if (!asterisk || strlen(asterisk) < 3) {
        return false;
    }

    uint8_t calc_csum = 0;
    for (const char *p = sentence + 1; p < asterisk; p++) {
        calc_csum ^= (uint8_t)(*p);
    }

    uint8_t msg_csum = (uint8_t)strtol(asterisk + 1, NULL, 16);
    return (calc_csum == msg_csum);
}

/**
 * @brief Converts NMEA ddmm.mmmm (or dddmm.mmmm) + N/S/E/W hemisphere to signed decimal degrees.
 */
static double nmea_to_decimal_degrees(const char *raw_coord, const char *hemi) {
    if (!raw_coord || !hemi || raw_coord[0] == '\0' || hemi[0] == '\0') {
        return 0.0;
    }

    double val = strtod(raw_coord, NULL);
    int degrees = (int)(val / 100.0);
    double minutes = val - (degrees * 100.0);
    double dec = (double)degrees + (minutes / 60.0);

    if (hemi[0] == 'S' || hemi[0] == 'W') {
        dec = -dec;
    }
    return dec;
}

/**
 * @brief Parses a $GPRMC (or $GNRMC) sentence into current_data.
 * Format: $GPRMC,hhmmss.ss,A,llll.ll,a,yyyyy.yy,a,x.x,x.x,ddmmyy,x.x,a*hh
 */
static void parse_gprmc(char *line) {
    char *fields[15] = {0};
    int count = 0;
    char *token;

    while ((token = strsep(&line, ",*")) != NULL && count < 15) {
        fields[count++] = token;
    }
    if (count < 10) {
        return;
    }

    /* Field 1: UTC Time */
    if (fields[1][0] != '\0') {
        strncpy(current_data.utc_time, fields[1], sizeof(current_data.utc_time) - 1);
    }

    /* Field 2: Status ('A' = Active/Valid, 'V' = Void) */
    current_data.fix_valid = (fields[2][0] == 'A');

    /* Fields 3-6: Latitude, N/S, Longitude, E/W */
    if (current_data.fix_valid) {
        current_data.latitude  = nmea_to_decimal_degrees(fields[3], fields[4]);
        current_data.longitude = nmea_to_decimal_degrees(fields[5], fields[6]);

        /* Field 7: Speed over ground in knots */
        if (fields[7][0] != '\0') {
            current_data.speed_knots = strtod(fields[7], NULL);
            current_data.speed_kmh   = current_data.speed_knots * 1.852;
        }

        /* Field 8: Course over ground in degrees */
        if (fields[8][0] != '\0') {
            current_data.course_deg = strtod(fields[8], NULL);
        }
    }

    /* Field 9: UTC Date (ddmmyy) */
    if (fields[9][0] != '\0') {
        strncpy(current_data.utc_date, fields[9], sizeof(current_data.utc_date) - 1);
    }
}

/**
 * @brief Parses a $GPGGA (or $GNGGA) sentence into current_data.
 * Format: $GPGGA,hhmmss.ss,llll.ll,a,yyyyy.yy,a,x,xx,x.x,x.x,M,x.x,M,x.x,xxxx*hh
 */
static void parse_gpgga(char *line) {
    char *fields[16] = {0};
    int count = 0;
    char *token;

    while ((token = strsep(&line, ",*")) != NULL && count < 16) {
        fields[count++] = token;
    }
    if (count < 10) {
        return;
    }

    /* Field 6: Fix quality (0 = invalid, 1 = GPS, 2 = DGPS) */
    int qual = atoi(fields[6]);
    current_data.fix_quality = (enum gps_fix_quality)qual;
    current_data.fix_valid   = (qual > 0);

    /* Field 7: Number of satellites in use */
    if (fields[7][0] != '\0') {
        current_data.satellites_used = (uint8_t)atoi(fields[7]);
    }

    if (current_data.fix_valid) {
        current_data.latitude  = nmea_to_decimal_degrees(fields[2], fields[3]);
        current_data.longitude = nmea_to_decimal_degrees(fields[4], fields[5]);

        /* Field 9: Altitude in meters */
        if (fields[9][0] != '\0') {
            current_data.altitude_m = strtod(fields[9], NULL);
        }
    }
}

/**
 * @brief Reads a single '\n'-terminated NMEA line from the UART port.
 */
static int read_nmea_line(char *buf, size_t max_len) {
    size_t idx = 0;
    char ch;

    while (idx < max_len - 1) {
        ssize_t n = read(uart_fd, &ch, 1);
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("Error reading from GPS UART");
            return ERR;
        }
        if (n == 0) {
            return 0; /* Read timeout */
        }

        if (ch == '\r') {
            continue;
        }
        if (ch == '\n') {
            buf[idx] = '\0';
            return (int)idx;
        }
        buf[idx++] = ch;
    }

    buf[idx] = '\0';
    return (int)idx;
}

/**
 * @brief Initializes the UART port for the GPS6MV2 at 9600 baud 8N1.
 * @param uart_dev Path to the Linux serial port (e.g., "/dev/ttyS1").
 * @return 0 on success, ERR on failure.
 */
int gps6mv2_init(const char *uart_dev) {
    struct termios tty;

    if (gps_initialized) {
        printf("GPS6MV2 already initialized\n");
        return 0;
    }
    if (!uart_dev) {
        fprintf(stderr, "Invalid UART device path\n");
        return ERR;
    }

    memset(&current_data, 0, sizeof(current_data));

    uart_fd = open(uart_dev, O_RDWR | O_NOCTTY);
    if (uart_fd < 0) {
        perror("Error opening GPS UART device");
        return ERR;
    }

    if (tcgetattr(uart_fd, &orig_termios) < 0) {
        perror("Error getting UART attributes");
        close(uart_fd);
        uart_fd = -1;
        return ERR;
    }

    tty = orig_termios;
    cfmakeraw(&tty);
    cfsetispeed(&tty, B9600);
    cfsetospeed(&tty, B9600);

    tty.c_cflag |= (CLOCAL | CREAD); /* Enable receiver, ignore modem control lines */
    tty.c_cflag &= ~CSTOPB;          /* 1 stop bit */
    tty.c_cflag &= ~CRTSCTS;         /* Disable hardware flow control */

    /* Block up to 1.0 second (10 deciseconds) waiting for incoming bytes */
    tty.c_cc[VMIN]  = 0;
    tty.c_cc[VTIME] = 10;

    if (tcsetattr(uart_fd, TCSANOW, &tty) < 0) {
        perror("Error configuring GPS UART port");
        close(uart_fd);
        uart_fd = -1;
        return ERR;
    }

    tcflush(uart_fd, TCIOFLUSH);
    gps_initialized = true;
    printf("GPS6MV2 initialized on %s (9600 8N1)\n", uart_dev);
    return 0;
}

/**
 * @brief Restores original UART settings and closes the serial port.
 */
int gps6mv2_deinit(void) {
    if (!gps_initialized) {
        fprintf(stderr, "GPS6MV2 was not initialized\n");
        return ERR;
    }

    if (uart_fd >= 0) {
        tcsetattr(uart_fd, TCSANOW, &orig_termios);
        close(uart_fd);
        uart_fd = -1;
    }

    memset(&current_data, 0, sizeof(current_data));
    gps_initialized = false;
    printf("GPS6MV2 deinitialized\n");
    return 0;
}

/**
 * @brief Reads incoming NMEA sentences and updates out_data with the latest fix.
 * @param out_data Pointer to struct gps_data to populate.
 * @return 0 on success, ERR on failure.
 */
int gps6mv2_read_data(struct gps_data *out_data) {
    char line[NMEA_MAX_LEN];
    bool got_rmc = false;
    bool got_gga = false;

    if (!gps_initialized || !out_data) {
        fprintf(stderr, "GPS6MV2 not initialized or invalid output pointer\n");
        return ERR;
    }

    /* Read up to MAX_LINES_PER_READ sentences to capture both RMC and GGA */
    for (int i = 0; i < MAX_LINES_PER_READ && !(got_rmc && got_gga); i++) {
        int len = read_nmea_line(line, sizeof(line));
        if (len < 0) {
            return ERR;
        }
        if (len == 0) {
            break; /* Timeout reached */
        }

        if (!verify_nmea_checksum(line)) {
            continue;
        }

        if (strncmp(line, "$GPRMC", 6) == 0 || strncmp(line, "$GNRMC", 6) == 0) {
            parse_gprmc(line);
            got_rmc = true;
        } else if (strncmp(line, "$GPGGA", 6) == 0 || strncmp(line, "$GNGGA", 6) == 0) {
            parse_gpgga(line);
            got_gga = true;
        }
    }

    *out_data = current_data;
    return 0;
}
