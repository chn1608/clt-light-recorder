#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>

/* 供 newlib-nano 的 snprintf/vsnprintf 使用的最小系统调用。
 * 本工程不使用文件系统，_write 仅丢弃数据；_sbrk 使用链接脚本中的 _end/_estack。 */
extern uint8_t _end;
extern uint8_t _estack;

void *_sbrk(ptrdiff_t incr)
{
    static uint8_t *heap_end = NULL;
    uint8_t *prev;
    uint8_t *limit = &_estack - 0x400;   /* 预留主栈空间 */

    if (heap_end == NULL)
    {
        heap_end = &_end;
    }

    prev = heap_end;
    if (heap_end + incr > limit)
    {
        errno = ENOMEM;
        return (void *)-1;
    }

    heap_end += incr;
    return prev;
}

int _write(int file, char *ptr, int len)
{
    (void)file;
    (void)ptr;
    return len;
}

int _read(int file, char *ptr, int len)
{
    (void)file;
    (void)ptr;
    (void)len;
    return 0;
}

int _close(int file)
{
    (void)file;
    return -1;
}

int _fstat(int file, struct stat *st)
{
    (void)file;
    st->st_mode = S_IFCHR;
    return 0;
}

int _isatty(int file)
{
    (void)file;
    return 1;
}

int _lseek(int file, int ptr, int dir)
{
    (void)file;
    (void)ptr;
    (void)dir;
    return 0;
}

int _getpid(void)
{
    return 1;
}

int _kill(int pid, int sig)
{
    (void)pid;
    (void)sig;
    errno = EINVAL;
    return -1;
}
