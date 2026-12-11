// iot_sensor.c
// CS375 Lab 11 - Advanced Virtual IoT Device and Driver

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/random.h>
#include <linux/uaccess.h>
#include <linux/semaphore.h>
#include <linux/ioctl.h>
#include <linux/ktime.h>
#include <linux/version.h>
#include <linux/string.h>
#include <linux/errno.h>

#define DEVICE_NAME "iot_sensor"
#define LOG_DEVICE_NAME "iot_log"
#define MAX_SIZE 64
#define LOG_SIZE 1024
#define MAX_LOG_ENTRIES 50

#define IOC_MAGIC 'k'
#define IOC_SET_SENSOR _IOW(IOC_MAGIC, 1, int)
#define IOC_SET_UNITS _IOW(IOC_MAGIC, 2, int)
#define IOC_SET_RANGE _IOW(IOC_MAGIC, 3, struct sensor_range)

enum sensor_type {
    TEMP = 0,
    HUMIDITY = 1,
    PRESSURE = 2
};

enum temp_unit {
    CELSIUS = 0,
    FAHRENHEIT = 1
};

struct sensor_range {
    int min;
    int max;
};

struct log_entry {
    char data[MAX_SIZE];
    time64_t timestamp;
};

struct iot_device_state {
    enum sensor_type type;
    enum temp_unit unit;
    struct sensor_range range;
    struct semaphore sem;
    struct log_entry logs[MAX_LOG_ENTRIES];
    unsigned int log_index;
    int custom_value;
    bool custom_value_valid;
};

static struct iot_device_state device_state;

static dev_t sensor_dev_number;
static dev_t log_dev_number;

static struct cdev sensor_cdev;
static struct cdev log_cdev;

static struct class *sensor_class;
static struct class *log_class;

static struct device *sensor_device;
static struct device *log_device;


// Open sensor device
static int device_open(struct inode *inode, struct file *file)
{
    if (down_interruptible(&device_state.sem))
        return -ERESTARTSYS;

    pr_info("iot_sensor: device opened\n");
    return 0;
}


// Release sensor device
static int device_release(struct inode *inode, struct file *file)
{
    up(&device_state.sem);

    pr_info("iot_sensor: device released\n");
    return 0;
}


// Store sensor reading in log
static void add_log_entry(const char *message)
{
    struct log_entry *entry;

    entry = &device_state.logs[device_state.log_index];

    strscpy(entry->data, message, sizeof(entry->data));

    entry->timestamp = ktime_get_real_seconds();

    device_state.log_index =
        (device_state.log_index + 1) % MAX_LOG_ENTRIES;
}


// Read sensor data
static ssize_t device_read(
    struct file *file,
    char __user *buffer,
    size_t length,
    loff_t *offset)
{
    char data[MAX_SIZE];

    int value;
    int random_value;
    int written;

    unsigned int span;

    // Simulate 5% sensor failure
    get_random_bytes(&random_value, sizeof(random_value));

    if ((random_value & 0x7fffffff) % 100 < 5) {

        add_log_entry("Sensor failure: simulated -EIO");

        pr_warn("iot_sensor: simulated sensor failure\n");

        return -EIO;
    }

    // Use custom value if written by user
    if (device_state.custom_value_valid) {

        value = device_state.custom_value;

    } else {

        get_random_bytes(&random_value, sizeof(random_value));

        span = (unsigned int)(
            device_state.range.max -
            device_state.range.min + 1
        );

        if (span == 0)
            return -EINVAL;

        value = device_state.range.min +
                ((unsigned int)random_value % span);
    }

    // Format sensor output
    switch (device_state.type) {

        case TEMP:

            written = scnprintf(
                data,
                sizeof(data),
                "Temperature: %d %s\n",
                value,
                device_state.unit == CELSIUS ? "C" : "F"
            );

            break;

        case HUMIDITY:

            written = scnprintf(
                data,
                sizeof(data),
                "Humidity: %d%%\n",
                value
            );

            break;

        case PRESSURE:

            written = scnprintf(
                data,
                sizeof(data),
                "Pressure: %d hPa\n",
                value
            );

            break;

        default:
            return -EINVAL;
    }

    add_log_entry(data);

    if (length < written)
        written = (int)length;

    if (copy_to_user(buffer, data, written))
        return -EFAULT;

    return written;
}


// Write custom sensor value
static ssize_t device_write(
    struct file *file,
    const char __user *buffer,
    size_t length,
    loff_t *offset)
{
    char input[MAX_SIZE];

    size_t bytes_to_copy;

    int value;

    if (length == 0)
        return 0;

    bytes_to_copy = min(length, sizeof(input) - 1);

    if (copy_from_user(input, buffer, bytes_to_copy))
        return -EFAULT;

    input[bytes_to_copy] = '\0';

    if (kstrtoint(strim(input), 10, &value))
        return -EINVAL;

    if (value < device_state.range.min ||
        value > device_state.range.max)
        return -EINVAL;

    device_state.custom_value = value;

    device_state.custom_value_valid = true;

    add_log_entry("Custom sensor value updated through write()");

    pr_info("iot_sensor: custom value set to %d\n", value);

    return bytes_to_copy;
}


// Configure sensor using IOCTL
static long device_ioctl(
    struct file *file,
    unsigned int cmd,
    unsigned long arg)
{
    int sensor;

    struct sensor_range new_range;

    switch (cmd) {

        case IOC_SET_SENSOR:

            if (copy_from_user(
                &sensor,
                (int __user *)arg,
                sizeof(sensor)))
                return -EFAULT;

            if (sensor < TEMP || sensor > PRESSURE)
                return -EINVAL;

            device_state.type = sensor;

            device_state.custom_value_valid = false;

            if (sensor == TEMP) {

                device_state.range.min = 0;
                device_state.range.max = 50;

            } else if (sensor == HUMIDITY) {

                device_state.range.min = 0;
                device_state.range.max = 100;

            } else {

                device_state.range.min = 900;
                device_state.range.max = 1100;
            }

            break;


        case IOC_SET_UNITS:

            if (copy_from_user(
                &sensor,
                (int __user *)arg,
                sizeof(sensor)))
                return -EFAULT;

            if (device_state.type != TEMP ||
                (sensor != CELSIUS && sensor != FAHRENHEIT))
                return -EINVAL;

            device_state.unit = sensor;

            break;


        case IOC_SET_RANGE:

            if (copy_from_user(
                &new_range,
                (struct sensor_range __user *)arg,
                sizeof(new_range)))
                return -EFAULT;

            if (new_range.min >= new_range.max)
                return -EINVAL;

            if (device_state.type == HUMIDITY &&
                (new_range.min < 0 || new_range.max > 100))
                return -EINVAL;

            if (device_state.type == PRESSURE &&
                (new_range.min < 900 || new_range.max > 1100))
                return -EINVAL;

            if (device_state.type == TEMP &&
                (new_range.min < 0 || new_range.max > 122))
                return -EINVAL;

            device_state.range = new_range;

            device_state.custom_value_valid = false;

            break;


        default:
            return -ENOTTY;
    }

    pr_info("iot_sensor: ioctl configuration updated\n");

    return 0;
}


// Read sensor logs
static ssize_t log_read(
    struct file *file,
    char __user *buffer,
    size_t length,
    loff_t *offset)
{
    char log_data[LOG_SIZE];

    size_t used = 0;
    size_t bytes_to_copy;

    unsigned int i;

    memset(log_data, 0, sizeof(log_data));

    // Print entries oldest to newest
    for (i = 0; i < MAX_LOG_ENTRIES; i++) {

        unsigned int index =
            (device_state.log_index + i) % MAX_LOG_ENTRIES;

        struct log_entry *entry = &device_state.logs[index];

        int written;

        if (entry->timestamp == 0)
            continue;

        written = scnprintf(
            log_data + used,
            LOG_SIZE - used,
            "[%lld] %s",
            (long long)entry->timestamp,
            entry->data
        );

        used += written;

        if (used >= LOG_SIZE - 1)
            break;
    }

    if (used == 0) {

        used = scnprintf(
            log_data,
            sizeof(log_data),
            "No sensor readings logged yet.\n"
        );
    }

    bytes_to_copy = min(length, used);

    if (copy_to_user(buffer, log_data, bytes_to_copy))
        return -EFAULT;

    return bytes_to_copy;
}


// Sensor file operations
static const struct file_operations sensor_fops = {

    .owner = THIS_MODULE,
    .open = device_open,
    .release = device_release,
    .read = device_read,
    .write = device_write,
    .unlocked_ioctl = device_ioctl,
    .llseek = no_llseek,
};


// Log file operations
static const struct file_operations log_fops = {

    .owner = THIS_MODULE,
    .read = log_read,
    .llseek = no_llseek,
};


// Initialize driver
static int __init iot_sensor_init(void)
{
    int ret;

    memset(&device_state, 0, sizeof(device_state));

    sema_init(&device_state.sem, 1);

    device_state.type = TEMP;
    device_state.unit = CELSIUS;

    device_state.range.min = 0;
    device_state.range.max = 50;

    // Register sensor device
    ret = alloc_chrdev_region(
        &sensor_dev_number, 0, 1, DEVICE_NAME
    );

    if (ret < 0)
        return ret;

    // Register log device
    ret = alloc_chrdev_region(
        &log_dev_number, 0, 1, LOG_DEVICE_NAME
    );

    if (ret < 0)
        goto err_sensor_region;

    // Initialize sensor character device
    cdev_init(&sensor_cdev, &sensor_fops);

    sensor_cdev.owner = THIS_MODULE;

    ret = cdev_add(&sensor_cdev, sensor_dev_number, 1);

    if (ret < 0)
        goto err_log_region;

    // Initialize log character device
    cdev_init(&log_cdev, &log_fops);

    log_cdev.owner = THIS_MODULE;

    ret = cdev_add(&log_cdev, log_dev_number, 1);

    if (ret < 0)
        goto err_sensor_cdev;

    // Create sensor class
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 4, 0)
    sensor_class = class_create(DEVICE_NAME);
#else
    sensor_class = class_create(THIS_MODULE, DEVICE_NAME);
#endif

    if (IS_ERR(sensor_class)) {

        ret = PTR_ERR(sensor_class);

        goto err_log_cdev;
    }

    // Create log class
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 4, 0)
    log_class = class_create(LOG_DEVICE_NAME);
#else
    log_class = class_create(THIS_MODULE, LOG_DEVICE_NAME);
#endif

    if (IS_ERR(log_class)) {

        ret = PTR_ERR(log_class);

        goto err_sensor_class;
    }

    // Create sensor device
    sensor_device = device_create(
        sensor_class,
        NULL,
        sensor_dev_number,
        NULL,
        DEVICE_NAME
    );

    if (IS_ERR(sensor_device)) {

        ret = PTR_ERR(sensor_device);

        goto err_log_class;
    }

    // Create log device
    log_device = device_create(
        log_class,
        NULL,
        log_dev_number,
        NULL,
        LOG_DEVICE_NAME
    );

    if (IS_ERR(log_device)) {

        ret = PTR_ERR(log_device);

        goto err_sensor_device;
    }

    pr_info(
        "iot_sensor: initialized; sensor major=%d, log major=%d\n",
        MAJOR(sensor_dev_number),
        MAJOR(log_dev_number)
    );

    return 0;


err_sensor_device:
    device_destroy(sensor_class, sensor_dev_number);

err_log_class:
    class_destroy(log_class);

err_sensor_class:
    class_destroy(sensor_class);

err_log_cdev:
    cdev_del(&log_cdev);

err_sensor_cdev:
    cdev_del(&sensor_cdev);

err_log_region:
    unregister_chrdev_region(log_dev_number, 1);

err_sensor_region:
    unregister_chrdev_region(sensor_dev_number, 1);

    return ret;
}


// Unload driver
static void __exit iot_sensor_exit(void)
{
    device_destroy(log_class, log_dev_number);

    device_destroy(sensor_class, sensor_dev_number);

    class_destroy(log_class);

    class_destroy(sensor_class);

    cdev_del(&log_cdev);

    cdev_del(&sensor_cdev);

    unregister_chrdev_region(log_dev_number, 1);

    unregister_chrdev_region(sensor_dev_number, 1);

    pr_info("iot_sensor: unloaded\n");
}


module_init(iot_sensor_init);

module_exit(iot_sensor_exit);

MODULE_LICENSE("GPL");

MODULE_AUTHOR("CS375 Lab");

MODULE_DESCRIPTION("Advanced Virtual IoT Multi-Sensor Driver");

MODULE_VERSION("1.0");
