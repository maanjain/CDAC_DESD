#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>

int main()
{
    int fd;
    char buf[2];

    fd = open("/dev/ir_sensor", O_RDONLY);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    read(fd, buf, 2);
    close(fd);

    if (buf[0] == '1')
        printf("Obstacle detected\n");
    else
        printf("No obstacle\n");

    return 0;
}

