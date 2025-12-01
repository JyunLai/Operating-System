#include <linux/module.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/cdev.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#include <linux/utsname.h>
#include <linux/mm.h>
#include <linux/sched/signal.h>
#include <linux/timekeeping.h>
#include <linux/jiffies.h>
#include <linux/processor.h>

static const char *logo_lines[] = {
  "         .-.        ",
  "        (.. |       ",
  "        <>  |       ",
  "       / --- \\      ",
  "      ( |   | )     ",
  "    |\\\\_)__(_//|    ",
  "   <__)------(__>   ",
  "                    "
};
#define LOGO_LINES_NUM 8

#define DEVICE_NAME "kfetch"
#define CLASS_NAME "kfetch"

MODULE_LICENSE("GPL");
MODULE_AUTHOR("314553031");
MODULE_DESCRIPTION("System Information Fetching Kernel Module");

#define KFETCH_NUM_INFO 6
#define KFETCH_RELEASE (1 << 0)
#define KFETCH_CPU_MODEL (1 << 1)
#define KFETCH_CPU_CPUS (1 << 2)
#define KFETCH_MEM (1 << 3)
#define KFETCH_UPTIME (1 << 4)
#define KFETCH_NUM_PROCS (1 << 5)
#define KFETCH_FULL_INFO ((1 << KFETCH_NUM_INFO) - 1)

static int major_number;
static struct class* kfetch_class = NULL;
static struct device* kfetch_device = NULL;
static DEFINE_MUTEX(kfetch_mutex);
static int mask_info = KFETCH_FULL_INFO;
static char kfetch_buf[2048];

static int kfetch_open(struct inode *, struct file *);
static int kfetch_release(struct inode *, struct file *);
static ssize_t kfetch_read(struct file *, char __user *, size_t, loff_t *);
static ssize_t kfetch_write(struct file *, const char __user *, size_t, loff_t *);

static struct file_operations fops = {
    .owner = THIS_MODULE,
    .open = kfetch_open,
    .read = kfetch_read,
    .write = kfetch_write,
    .release = kfetch_release,
};

static int kfetch_open(struct inode *inodep, struct file *filep) {
    if (!mutex_trylock(&kfetch_mutex)) {
        printk(KERN_ALERT "kfetch: Device in use by another process");
        return -EBUSY;
    }
    printk(KERN_INFO "kfetch: Device has been opened\n");
    return 0;
}

static int kfetch_release(struct inode *inodep, struct file *filep) {
    mutex_unlock(&kfetch_mutex);
    printk(KERN_INFO "kfetch: Device successfully closed\n");
    return 0;
}

static ssize_t kfetch_write(struct file *filep, const char __user *buffer, size_t len, loff_t *offset) {
    int user_mask = 0;
    size_t copy_size = (len < sizeof(int)) ? len : sizeof(int);

    if (copy_from_user(&user_mask, buffer, copy_size)) {
        return -EFAULT;
    }
    mask_info = user_mask;
    printk(KERN_INFO "kfetch: Received mask: %d\n", mask_info);
    return len;
}

static ssize_t kfetch_read(struct file *filep, char __user *buffer, size_t len, loff_t *offset) {
    struct new_utsname *uts;
    struct sysinfo i;
    struct task_struct *task;
    int num_procs = 0;
    u64 uptime_ns;
    unsigned long uptime_min;

    char info_lines[KFETCH_NUM_INFO][64];
    int info_count = 0;
    char *final_ptr = kfetch_buf;
    int line_idx;

    if (*offset > 0)
        return 0;

    uts = init_utsname();
    si_meminfo(&i);

    for_each_process(task) {
        num_procs++;
    }

    uptime_ns = ktime_get_boottime_ns();
    uptime_min = uptime_ns / 60000000000ULL;

    if (mask_info & KFETCH_RELEASE) {
        snprintf(info_lines[info_count++], 64, "Kernel: %s", uts->release);
    }
    if (mask_info & KFETCH_CPU_MODEL) {
        snprintf(info_lines[info_count++], 64, "CPU: QEMU 64-bit RISC-V");
    }
    if (mask_info & KFETCH_CPU_CPUS) {
        snprintf(info_lines[info_count++], 64, "CPUs: %d / %d", num_online_cpus(), num_possible_cpus());
    }
    if (mask_info & KFETCH_MEM) {
        long total_mb = (i.totalram * i.mem_unit) / 1024 / 1024;
        long free_mb = (i.freeram * i.mem_unit) / 1024 / 1024;
        snprintf(info_lines[info_count++], 64, "Mem: %ld MB / %ld MB", free_mb, total_mb);
    }
    if (mask_info & KFETCH_NUM_PROCS) {
        snprintf(info_lines[info_count++], 64, "Procs: %d", num_procs);
    }
    if (mask_info & KFETCH_UPTIME) {
        snprintf(info_lines[info_count++], 64, "Uptime: %lu mins", uptime_min);
    }

    memset(kfetch_buf, 0, sizeof(kfetch_buf));

    for (line_idx = 0; line_idx < LOGO_LINES_NUM; line_idx++) {
        final_ptr += sprintf(final_ptr, "%s", logo_lines[line_idx]);

        if (line_idx == 0) {
            final_ptr += sprintf(final_ptr, "%s", uts->nodename);
        }
        else if (line_idx == 1) {
            int h_len = strlen(uts->nodename);
            for (int j = 0; j < h_len; j++) {
                *final_ptr++ = '-';
            }
        }
        else {
            int info_idx = line_idx - 2;
            if (info_idx < info_count) {
                final_ptr += sprintf(final_ptr, "%s", info_lines[info_idx]);
            }
        }

        *final_ptr++ = '\n';
    }
    *final_ptr = '\0';

    if (copy_to_user(buffer, kfetch_buf, strlen(kfetch_buf))) {
        return -EFAULT;
    }
    *offset += strlen(kfetch_buf);
    return strlen(kfetch_buf);
}

static int __init kfetch_init(void) {
    printk(KERN_INFO "kfetch: Initializing the kfetch LKM\n");

    major_number = register_chrdev(0, DEVICE_NAME, &fops);
    if (major_number < 0) {
        printk(KERN_ALERT "kfetch: Failed to register a major number\n");
        return major_number;
    }

    kfetch_class = class_create(CLASS_NAME);
    if (IS_ERR(kfetch_class)) {
        unregister_chrdev(major_number, DEVICE_NAME);
        printk(KERN_ALERT "kfetch: Failed to register device class\n");
        return PTR_ERR(kfetch_class);
    }

    kfetch_device = device_create(kfetch_class, NULL, MKDEV(major_number, 0), NULL, DEVICE_NAME);
    if (IS_ERR(kfetch_device)) {
        class_destroy(kfetch_class);
        unregister_chrdev(major_number, DEVICE_NAME);
        printk(KERN_ALERT "kfetch: Failed to create the deive\n");
        return PTR_ERR(kfetch_device);
    }

    printk(KERN_INFO "kfetch: Device class created correctly\n");
    return 0;
}

static void __exit kfetch_exit(void) {
    device_destroy(kfetch_class, MKDEV(major_number, 0));
    class_unregister(kfetch_class);
    class_destroy(kfetch_class);
    unregister_chrdev(major_number, DEVICE_NAME);
    printk(KERN_INFO "kfetch: Goodbye from the LKM!\n");
}

module_init(kfetch_init);
module_exit(kfetch_exit);