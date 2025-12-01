#include <linux/kernel.h>
#include <linux/syscalls.h>
#include <linux/uaccess.h>
#include <linux/slab.h>

SYSCALL_DEFINE2(revstr, char __user *, str, size_t, n)
{
    char *k_str;
    int i, j;
    long ret;

    k_str = kmalloc(n + 1, GFP_KERNEL);
    if (!k_str) {
        return -ENOMEM;
    }

    ret = copy_from_user(k_str, str, n);
    if (ret != 0) {
        kfree(k_str);
        return -EFAULT;
    }

    k_str[n] = '\0';

    printk(KERN_INFO "The origin string: %s\n", k_str);

    for (i = 0, j = n - 1; i < j; i++, j--) {
        char temp = k_str[i];
        k_str[i] = k_str[j];
        k_str[j] = temp;
    }

    printk(KERN_INFO "The reversed string: %s\n", k_str);

    ret = copy_to_user(str, k_str, n);
    if (ret != 0) {
        kfree(k_str);
        return -EFAULT;
    }

    kfree(k_str);
    return 0;
}