#ifndef _SYS_STAT_H
#define _SYS_STAT_H
/* what stat and fstat give: the inode as it is on the disk */
struct stat {
    unsigned short st_ino, st_mode;
    unsigned char st_nlink, st_uid;
    unsigned short st_size0;            /* low half */
    unsigned short st_addr[8];
    unsigned st_ctime, st_mtime;        /* 1/60 s since 1971 */
    unsigned short st_size1;            /* high half */
};
#define st_length(s) ((s)->st_size0 | (s)->st_size1 << 16)
#define S_ALLOC 0100000
#define S_DIR   040000
#define S_MOD   020000
#define S_LARGE 010000
#define S_SUID  040
#define S_EXEC  020
#define S_UREAD 010
#define S_UWRITE 04
#define S_OREAD 02
#define S_OWRITE 01
int stat(const char *, struct stat *);
int fstat(int, struct stat *);
int mkdir(const char *, ...);
#endif
