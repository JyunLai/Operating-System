#include <linux/kernel.h>
#include <linux/syscalls.h>
#include <linux/uaccess.h>
#include <linux/slab.h>
#include <linux/list.h>
#include <linux/mutex.h>
#include <linux/string.h>
#include <linux/errno.h>

struct temp_node
{
    char *string;
    size_t len;
    struct list_head list;
};

static LIST_HEAD(tempbuf_list);
static DEFINE_MUTEX(mutex);

#define TEMPBUF_PRINT 0
#define TEMPBUF_ADD 1
#define TEMPBUF_REMOVE 2

SYSCALL_DEFINE3(tempbuf, int, mode, void __user *, data, size_t, size)
{
    long ret = 0;
    struct temp_node *new_node, *node, *tmp_node;
    char *str_to_add_remove = NULL;
    char *print_buffer = NULL;
    size_t now_len = 0;
    size_t byte_to_copy = 0;
    bool find = false;

    switch (mode) {
        case TEMPBUF_ADD:
            str_to_add_remove = kmalloc(size + 1, GFP_KERNEL);
            if (!str_to_add_remove) {
                ret = -ENOMEM;
                goto out;
            }
            if (copy_from_user(str_to_add_remove, data, size)) {
                ret = -EFAULT;
                goto out_free_kstr;
            }
            str_to_add_remove[size] = '\0';
            new_node = kmalloc(sizeof(struct temp_node), GFP_KERNEL);
            if (!new_node) {
                ret = -ENOMEM;
                goto out_free_kstr;
            }
            new_node->string = str_to_add_remove;
            new_node->len = size;
            INIT_LIST_HEAD(&new_node->list);
            mutex_lock(&mutex);
            list_add_tail(&new_node->list, &tempbuf_list);
            mutex_unlock(&mutex);

            printk(KERN_INFO "[tempbuf] Added: %s\n", str_to_add_remove);
            ret = 0;
            goto out;
        
        case TEMPBUF_REMOVE:
            str_to_add_remove = kmalloc(size + 1, GFP_KERNEL);
            if (!str_to_add_remove) {
                ret = -ENOMEM;
                goto out;
            }
            if (copy_from_user(str_to_add_remove, data, size)) {
                ret = -EFAULT;
                goto out_free_kstr;
            }
            str_to_add_remove[size] = '\0';
            mutex_lock(&mutex);
            list_for_each_entry_safe(node, tmp_node, &tempbuf_list, list) {
                if (node->len == size && strncmp(node->string, str_to_add_remove, size) == 0) {
                    printk(KERN_INFO "[tempbuf] Removed: %s\n", node->string);
                    list_del(&node->list);
                    kfree(node->string);
                    kfree(node);
                    find = true;
                    break;
                }
            }
            mutex_unlock(&mutex);
            if (find) {
                ret = 0;
            }
            else {
                ret = -ENOENT;
            }
            goto out_free_kstr;

        case TEMPBUF_PRINT:
            print_buffer = kmalloc(513, GFP_KERNEL);
            if (!print_buffer) {
                ret = -ENOMEM;
                goto out;
            }
            print_buffer[0] = '\0';
            mutex_lock(&mutex);
            list_for_each_entry(node, &tempbuf_list, list) {
                size_t required = now_len + (now_len > 0 ? 1 : 0) + node->len;
                if (required >= 513) {
                    printk(KERN_WARNING "[tempbuf] Print buffer overflow, truncating output.\n");
                    break;
                }
                if (now_len > 0) {
                    print_buffer[now_len++] = ' ';
                }
                memcpy(&print_buffer[now_len], node->string, node->len);
                now_len += node->len;
            }
            print_buffer[now_len] = '\0';
            mutex_unlock(&mutex);
            
            printk(KERN_INFO "[tempbuf] %s\n", print_buffer);
            byte_to_copy = min(now_len, size);
            if (copy_to_user(data, print_buffer, byte_to_copy)) {
                ret = -EFAULT;
                goto out_free_kprint;
            }
            ret = byte_to_copy;
            goto out_free_kprint;

        default:
            ret = -EINVAL;
            goto out;
    }
    out_free_kprint:
        kfree(print_buffer);
        goto out;

    out_free_kstr:
        kfree(str_to_add_remove);

    out:
        return ret;
}
