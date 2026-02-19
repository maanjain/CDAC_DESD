#include <linux/module.h>
#include <linux/fs.h>
#include <linux/device.h>
#include <linux/cdev.h>
#include <linux/gpio.h>
#include <linux/uaccess.h>

#define IR_GPIO 60     // P9_12 → GPIO1_28 → 60
#define DEVNAME "ir_sensor"

static dev_t devno;
static struct class *ir_class;
static struct cdev ir_cdev;

/* file operations */
static int ir_open(struct inode *inode, struct file *file)
{
    pr_info("ir_sensor: device opened\n");
    return 0;
}

static int ir_close(struct inode *inode, struct file *file)
{
    pr_info("ir_sensor: device closed\n");
    return 0;
}

static ssize_t ir_read(struct file *file, char __user *ubuf,
                       size_t count, loff_t *ppos)
{
    char kbuf[2];
    int gpio_val;

    if (*ppos > 0)
        return 0;   // EOF handling

    gpio_val = gpio_get_value(IR_GPIO);

    /* Active LOW sensor */
    if (gpio_val == 0)
        kbuf[0] = '1';   // obstacle detected
    else
        kbuf[0] = '0';   // no obstacle

    kbuf[1] = '\n';

    if (copy_to_user(ubuf, kbuf, 2))
        return -EFAULT;

    *ppos = 2;
    return 2;
}

static struct file_operations ir_fops = {
    .owner   = THIS_MODULE,
    .open    = ir_open,
    .release = ir_close,
    .read    = ir_read,
};

/* module init */
static int __init ir_init(void)
{
    int ret;

    pr_info("ir_sensor: init\n");

    ret = alloc_chrdev_region(&devno, 0, 1, DEVNAME);
    if (ret < 0)
        return ret;

    ir_class = class_create(THIS_MODULE, DEVNAME);
    if (IS_ERR(ir_class))
        goto class_fail;

    device_create(ir_class, NULL, devno, NULL, DEVNAME);

    cdev_init(&ir_cdev, &ir_fops);
    ret = cdev_add(&ir_cdev, devno, 1);
    if (ret < 0)
        goto cdev_fail;

    if (!gpio_is_valid(IR_GPIO)) {
        pr_err("ir_sensor: invalid GPIO %d\n", IR_GPIO);
        goto gpio_fail;
    }

    ret = gpio_request(IR_GPIO, "ir_sensor_gpio");
    if (ret)
        goto gpio_fail;

    ret = gpio_direction_input(IR_GPIO);
    if (ret)
        goto dir_fail;

    pr_info("ir_sensor: GPIO %d configured as input\n", IR_GPIO);
    return 0;

dir_fail:
    gpio_free(IR_GPIO);
gpio_fail:
    cdev_del(&ir_cdev);
cdev_fail:
    device_destroy(ir_class, devno);
    class_destroy(ir_class);
class_fail:
    unregister_chrdev_region(devno, 1);
    return -1;
}

/* module exit */
static void __exit ir_exit(void)
{
    gpio_free(IR_GPIO);
    cdev_del(&ir_cdev);
    device_destroy(ir_class, devno);
    class_destroy(ir_class);
    unregister_chrdev_region(devno, 1);
    pr_info("ir_sensor: exit\n");
}

module_init(ir_init);
module_exit(ir_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("You");
MODULE_DESCRIPTION("IR Obstacle Sensor Character Driver for BBB");

