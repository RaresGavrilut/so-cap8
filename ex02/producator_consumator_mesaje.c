/*
 * Problema 2 - producator_consumator_mesaje.c
 * Producator-consumator: bufferul finit simulat printr-o coada de mesaje.
 * Compilare: gcc -Wall producator_consumator_mesaje.c -o producator_consumator_mesaje
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <sys/msg.h>

union semun {                         /* pe Linux trebuie definita de programator */
    int val;                          /* pentru SETVAL */
    unsigned short *array;            /* pentru SETALL si GETALL */
};

void P(int id, int nr)                /* P (wait): scade semaforul nr cu 1; asteapta daca e 0 */
{
    struct sembuf op = { nr, -1, 0 };
    semop(id, &op, 1);
}

void V(int id, int nr)                /* V (signal): creste semaforul nr cu 1 */
{
    struct sembuf op = { nr, +1, 0 };
    semop(id, &op, 1);
}

int main(void)
{
        enum {
        BUF_SIZE = 5,
        TOTAL_ITEMS = 12,
        SEM_EMPTY = 0
    };

    struct msg_item {
        long mtype;
        int value;
    };

    int msgid = msgget(IPC_PRIVATE, IPC_CREAT | 0666);
    if (msgid == -1)
    {
        perror("Eroare la msgget");
        return 1;
    }

    int semid = semget(IPC_PRIVATE, 1, IPC_CREAT | 0666);
    if (semid == -1)
    {
        perror("Eroare la semget");
        msgctl(msgid, IPC_RMID, NULL);
        return 1;
    }

    union semun arg;
    arg.val = BUF_SIZE;
    if (semctl(semid, SEM_EMPTY, SETVAL, arg) == -1)
    {
        perror("Eroare la semctl SETVAL");
        msgctl(msgid, IPC_RMID, NULL);
        semctl(semid, 0, IPC_RMID);
        return 1;
    }

    pid_t pid = fork();
    if (pid < 0)
    {
        perror("Eroare la fork");
        msgctl(msgid, IPC_RMID, NULL);
        semctl(semid, 0, IPC_RMID);
        return 1;
    }

    if (pid == 0)
    {
        /* Procesul fiu: Consumator */
        struct msg_item msg;
        for (int i = 0; i < TOTAL_ITEMS; i++)
        {
            if (msgrcv(msgid, &msg, sizeof(msg.value), 1, 0) == -1)
            {
                perror("Eroare la msgrcv");
                _exit(1);
            }

            printf("Consumator: am extras %d\n", msg.value);
            fflush(stdout);

            V(semid, SEM_EMPTY);
            usleep(150000);
        }
        _exit(0);
    }

    /* Procesul parinte: Producator */
    for (int i = 0; i < TOTAL_ITEMS; i++)
    {
        P(semid, SEM_EMPTY);

        struct msg_item msg;
        msg.mtype = 1;
        msg.value = (i + 1) * 10;

        if (msgsnd(msgid, &msg, sizeof(msg.value), 0) == -1)
        {
            perror("Eroare la msgsnd");
            break;
        }

        printf("Producator: am produs %d\n", msg.value);
        fflush(stdout);
        usleep(100000);
    }

    waitpid(pid, NULL, 0);

    msgctl(msgid, IPC_RMID, NULL);
    semctl(semid, 0, IPC_RMID);


    return 0;
}
