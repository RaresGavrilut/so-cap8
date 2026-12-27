/*
 * Problema 2 - producator_consumator.c
 * Producator-consumator: buffer finit in memorie partajata, sincronizat cu semafoare.
 * Compilare: gcc -Wall producator_consumator.c -o producator_consumator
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
        SEM_EMPTY = 0,
        SEM_FULL  = 1,
        SEM_MUTEX = 2
    };

    struct shared_buffer {
        int data[BUF_SIZE];
        int in;
        int out;
    };

    int shmid = shmget(IPC_PRIVATE, sizeof(struct shared_buffer), IPC_CREAT | 0666);
    if (shmid == -1)
    {
        perror("Eroare la shmget");
        return 1;
    }

    struct shared_buffer *buf = (struct shared_buffer *)shmat(shmid, NULL, 0);
    if (buf == (struct shared_buffer *)-1)
    {
        perror("Eroare la shmat");
        return 1;
    }

    buf->in = 0;
    buf->out = 0;

    int semid = semget(IPC_PRIVATE, 3, IPC_CREAT | 0666);
    if (semid == -1)
    {
        perror("Eroare la semget");
        shmdt(buf);
        shmctl(shmid, IPC_RMID, NULL);
        return 1;
    }

    unsigned short init_vals[3] = { BUF_SIZE, 0, 1 };
    union semun arg;
    arg.array = init_vals;
    if (semctl(semid, 0, SETALL, arg) == -1)
    {
        perror("Eroare la semctl SETALL");
        shmdt(buf);
        shmctl(shmid, IPC_RMID, NULL);
        semctl(semid, 0, IPC_RMID);
        return 1;
    }

    pid_t pid = fork();
    if (pid < 0)
    {
        perror("Eroare la fork");
        shmdt(buf);
        shmctl(shmid, IPC_RMID, NULL);
        semctl(semid, 0, IPC_RMID);
        return 1;
    }

    if (pid == 0)
    {
        /* Procesul fiu: Consumator */
        for (int i = 0; i < TOTAL_ITEMS; i++)
        {
            P(semid, SEM_FULL);
            P(semid, SEM_MUTEX);

            int item = buf->data[buf->out];
            buf->out = (buf->out + 1) % BUF_SIZE;
            printf("Consumator: am extras %d (out=%d)\n", item, buf->out);
            fflush(stdout);

            V(semid, SEM_MUTEX);
            V(semid, SEM_EMPTY);

            usleep(150000);
        }

        shmdt(buf);
        _exit(0);
    }

    /* Procesul parinte: Producator */
    for (int i = 0; i < TOTAL_ITEMS; i++)
    {
        int item = (i + 1) * 10;

        P(semid, SEM_EMPTY);
        P(semid, SEM_MUTEX);

        buf->data[buf->in] = item;
        buf->in = (buf->in + 1) % BUF_SIZE;
        printf("Producator: am produs %d (in=%d)\n", item, buf->in);
        fflush(stdout);

        V(semid, SEM_MUTEX);
        V(semid, SEM_FULL);

        usleep(100000);
    }

    waitpid(pid, NULL, 0);

    shmdt(buf);
    shmctl(shmid, IPC_RMID, NULL);
    semctl(semid, 0, IPC_RMID);


    return 0;
}
