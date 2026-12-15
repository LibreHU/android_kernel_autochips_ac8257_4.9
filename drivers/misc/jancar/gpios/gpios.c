#include <linux/init.h>
#include <linux/gpio.h>
#include <linux/of_gpio.h>
#include <linux/module.h>
#include <linux/types.h>
#include <linux/fs.h>
#include <linux/proc_fs.h>
#include <linux/device.h>
#include <linux/miscdevice.h>
#include <asm/uaccess.h>

#define  MAGIC_NUMBER    'k'
#define   GPIO_IOCTL_OUTPUT_H      _IO(MAGIC_NUMBER    ,0)
#define   GPIO_IOCTL_OUTPUT_L      _IO(MAGIC_NUMBER    ,1)
#define   GPIO_IOCTL_INPUT         _IO(MAGIC_NUMBER    ,2)
#define   GPIO_IOCTL_GET_VALUE     _IO(MAGIC_NUMBER    ,3)

static struct device_node *gpio_ioctl_node = NULL;
#define OF_GET_NAMED_GPIO   "ac8227l_pin_"

static long misc_gpio_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    int ret = 0;
    int gpio_pin_ctrl = 0;
    unsigned int data = 0;
    char buffer[32] = {0};
    void __user *argp = (void __user *)arg;

    if (copy_from_user(&data, argp, sizeof(int)))
    {
        pr_info("[jancar]copy_from_user data:%d error.\n", data);
        return -1;
    }

    //pr_info("[jancar]command: %d, data:%d \n", cmd, data);
    //strcpy(buffer, OF_GET_NAMED_GPIO);
    //pr_info("[jancar]buffer:%s \n", buffer);
    snprintf(buffer, 32, "ac8227l_pin_%d", data);
    //pr_info("[jancar]OF_GET_NAMED_GPIO:%s \n", buffer);

    switch(cmd)
    {
    case GPIO_IOCTL_OUTPUT_H:
        gpio_ioctl_node = of_find_compatible_node(NULL, NULL, "mediatek,ac8227l-gpio-ioctl");
        if(gpio_ioctl_node)
        {
	    gpio_pin_ctrl = of_get_named_gpio(gpio_ioctl_node, buffer, 0);
	    gpio_request(gpio_pin_ctrl, "ac8227l_pin_ioctl");
	    gpio_direction_output(gpio_pin_ctrl, 1);
        }
        //pr_info("[jancar]config GPIO:%d is OUTPUT_L\n", data);
        break;
    case GPIO_IOCTL_OUTPUT_L:
        gpio_ioctl_node = of_find_compatible_node(NULL, NULL, "mediatek,ac8227l-gpio-ioctl");
        if(gpio_ioctl_node)
        {
            gpio_pin_ctrl = of_get_named_gpio(gpio_ioctl_node, buffer, 0);
            gpio_request(gpio_pin_ctrl, "ac8227l_pin_ioctl");
            gpio_direction_output(gpio_pin_ctrl, 0);
        }
        //pr_info("[jancar]config GPIO:%d is OUTPUT_L\n", data);
        break;
    case GPIO_IOCTL_INPUT:
        gpio_ioctl_node = of_find_compatible_node(NULL, NULL, "mediatek,ac8227l-gpio-ioctl");
        if(gpio_ioctl_node)
        {
            gpio_pin_ctrl = of_get_named_gpio(gpio_ioctl_node, buffer, 0);
            gpio_request(gpio_pin_ctrl, "ac8227l_pin_ioctl");
            gpio_direction_input(gpio_pin_ctrl);
        }
        //pr_info("[jancar]config GPIO:%d is input\n", data);
        break;
    case GPIO_IOCTL_GET_VALUE:
        gpio_ioctl_node = of_find_compatible_node(NULL, NULL, "mediatek,ac8227l-gpio-ioctl");
        if(gpio_ioctl_node)
        {
            gpio_pin_ctrl = of_get_named_gpio(gpio_ioctl_node, buffer, 0);
            gpio_request(gpio_pin_ctrl, "ac8227l_pin_ioctl");
            ret = gpio_get_value(gpio_pin_ctrl);
        }
        //pr_info("[jancar]gpio_get_value val:%d \n", ret);
        break;
    default:
        pr_info("cmd:%d not support!!!\n", cmd);
    }

    return ret;
}

static const struct file_operations gpios_ioctl_fops = {
    .owner      = THIS_MODULE,
    .unlocked_ioctl = misc_gpio_ioctl,
};

static struct miscdevice misc_gpio_dev = {
    MISC_DYNAMIC_MINOR,
    "gpios_ioctl",
    &gpios_ioctl_fops
};

static int __init misc_gpio_init(void)
{
    int ret = 0;

    ret = misc_register(&misc_gpio_dev);
    if(ret)
    {
        pr_info("Unable to register misc_gpio device.\n");
    }

    return ret;
}

static void misc_gpio_exit(void)
{
    misc_deregister(&misc_gpio_dev);

    return;
}

module_init(misc_gpio_init);
module_exit(misc_gpio_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("jancar gpios misc device");
