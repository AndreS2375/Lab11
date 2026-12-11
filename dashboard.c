// dashboard.c
// User-space dashboard for CS375 Virtual IoT Sensor Driver

#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <string.h>
#include <time.h>
#include <errno.h>

#define DEVICE_PATH "/dev/iot_sensor"
#define LOG_PATH "/dev/iot_log"

#define BUFFER_SIZE 64
#define LOG_SIZE 1024

#define IOC_MAGIC 'k'

#define IOC_SET_SENSOR _IOW(IOC_MAGIC, 1, int)
#define IOC_SET_UNITS _IOW(IOC_MAGIC, 2, int)

struct sensor_range {
    int min;
    int max;
};

#define IOC_SET_RANGE _IOW(IOC_MAGIC, 3, struct sensor_range)

enum {
    TEMP = 0,
    HUMIDITY = 1,
    PRESSURE = 2
};

enum {
    CELSIUS = 0,
    FAHRENHEIT = 1
};


// Display dashboard
static void print_dashboard(
    int fd,
    int log_fd,
    int sensor_type,
    int unit)
{
    char buffer[BUFFER_SIZE];
    char log_buffer[LOG_SIZE];

    ssize_t bytes_read;

    struct timespec start, end;

    double read_time;

    printf("\033[H\033[J");

    printf("=== IoT Sensor Dashboard ===\n");

    printf("Sensor Type: %s\n",
        sensor_type == TEMP ? "Temperature" :
        sensor_type == HUMIDITY ? "Humidity" :
        "Pressure"
    );

    if (sensor_type == TEMP) {

        printf("Units: %s\n",
            unit == CELSIUS ? "Celsius" : "Fahrenheit"
        );
    }

    // Measure reading latency
    clock_gettime(CLOCK_MONOTONIC, &start);

    bytes_read = read(
        fd,
        buffer,
        sizeof(buffer) - 1
    );

    clock_gettime(CLOCK_MONOTONIC, &end);

    read_time =
        (end.tv_sec - start.tv_sec) * 1000.0 +
        (end.tv_nsec - start.tv_nsec) / 1000000.0;

    if (bytes_read < 0) {

        printf(
            "Sensor Reading: Error (%s)\n",
            strerror(errno)
        );

    } else {

        buffer[bytes_read] = '\0';

        printf("Sensor Reading: %s", buffer);
    }

    printf("Read Latency: %.2f ms\n", read_time);

    // Read recent logs
    bytes_read = read(
        log_fd,
        log_buffer,
        sizeof(log_buffer) - 1
    );

    if (bytes_read > 0) {

        log_buffer[bytes_read] = '\0';

        printf("\nRecent Logs:\n%s", log_buffer);

    } else if (bytes_read < 0) {

        printf(
            "\nLog read error: %s\n",
            strerror(errno)
        );
    }
}


// Main program
int main(void)
{
    int fd = open(DEVICE_PATH, O_RDWR);

    int log_fd;

    int sensor_type = TEMP;

    int unit = CELSIUS;

    struct sensor_range temp_range = {0, 50};

    if (fd < 0) {

        perror("Failed to open sensor device");

        fprintf(
            stderr,
            "Is the kernel module loaded and /dev/iot_sensor present?\n"
        );

        return EXIT_FAILURE;
    }

    log_fd = open(LOG_PATH, O_RDONLY);

    if (log_fd < 0) {

        perror("Failed to open log device");

        close(fd);

        return EXIT_FAILURE;
    }

    // Configure sensor
    if (
        ioctl(fd, IOC_SET_SENSOR, &sensor_type) < 0 ||
        ioctl(fd, IOC_SET_UNITS, &unit) < 0 ||
        ioctl(fd, IOC_SET_RANGE, &temp_range) < 0
    ) {

        perror("ioctl sensor configuration");

        close(log_fd);

        close(fd);

        return EXIT_FAILURE;
    }

    printf("Press Ctrl+C to stop the dashboard.\n");

    sleep(1);

    // Main dashboard loop
    while (1) {

        print_dashboard(
            fd,
            log_fd,
            sensor_type,
            unit
        );

        sleep(2);
    }

    close(log_fd);

    close(fd);

    return EXIT_SUCCESS;
}
