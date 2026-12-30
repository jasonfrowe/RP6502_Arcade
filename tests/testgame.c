#include <fcntl.h>
#include <rp6502.h>
#include <stdint.h>
#include <unistd.h>

int main(void) {
    int fd = open("played.dat", O_WRONLY | O_CREAT | O_APPEND);
    write(fd, "x", 1);
    close(fd);
    for (uint8_t v = RIA.vsync; (uint8_t)(RIA.vsync - v) < 30;) {}
    return 0;
}
