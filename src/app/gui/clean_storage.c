#include "clean_storage.h"

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>

void clean_image_storage(void)
{
    const char *commands[] =
    {
        "rm -f image/image_storage/*.png",
        "rm -f image/image_storage/grid/*.png",
        "rm -f image/image_storage/word/*.png"
    };

    for (int i = 0; i < 3; i++)
    {
        pid_t pid = fork();

        if (pid < 0)
        {
            perror("fork");
            exit(EXIT_FAILURE);
        }

        if (pid == 0)
        {
            execl("/bin/sh", "sh", "-c", commands[i], NULL);
            perror("execl");
            exit(EXIT_FAILURE);
        }
    }

    for (int i = 0; i < 3; i++)
        wait(NULL);
}