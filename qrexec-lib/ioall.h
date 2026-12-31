int write_all(int fd, const void *buf, int size);
int read_all(int fd, void *buf, int size);
__attribute__((visibility("hidden")))
int copy_file_internal(int outfd, int infd, long long size,
                       unsigned long *crc32, int sparse);
int copy_fd_all(int fdout, int fdin);
void set_nonblock(int fd);
void set_block(int fd);
