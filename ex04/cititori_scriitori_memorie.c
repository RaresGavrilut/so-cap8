/*
 * Problema 4 - cititori_scriitori_memorie.c
 * Cititori/scriitori cu semafoare si memorie partajata.
 * Compilare: gcc -Wall cititori_scriitori_memorie.c -o cititori_scriitori_memorie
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
        READERS = 3,
        WRITERS = 2,
        CYCLES = 3,
        SEM_MUTEX = 0,
        SEM_WRITE = 1
    };

    struct shared_data {
        int read_count;
        int value;
        int last_writer;
    };

    int shmid = shmget(IPC_PRIVATE, sizeof(struct shared_data), IPC_CREAT | 0666);
    if (shmid == -1)
    {
        perror("Eroare la shmget");
        return 1;
    }

    struct shared_data *shm = (struct shared_data *)shmat(shmid, NULL, 0);
    if (shm == (struct shared_data *)-1)
    {
        perror("Eroare la shmat");
        shmctl(shmid, IPC_RMID, NULL);
        return 1;
    }

    shm->read_count = 0;
    shm->value = 0;
    shm->last_writer = -1;

    /* 2 semafoare: SEM_MUTEX (init 1) pt read_count, SEM_WRITE (init 1) pt acces exclusiv la resursa */
    int semid = semget(IPC_PRIVATE, 2, IPC_CREAT | 0666);
    if (semid == -1)
    {
        perror("Eroare la semget");
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        return 1;
    }

    unsigned short init_vals[2] = { 1, 1 };
    union semun arg;
    arg.array = init_vals;
    if (semctl(semid, 0, SETALL, arg) == -1)
    {
        perror("Eroare la semctl SETALL");
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        semctl(semid, 0, IPC_RMID);
        return 1;
    }

    /* Lansare cititori */
    for (int i = 0; i < READERS; i++)
    {
        pid_t pid = fork();
        if (pid < 0)
        {
            perror("Eroare la fork cititor");
            break;
        }
        if (pid == 0)
        {
            for (int c = 0; c < CYCLES; c++)
            {
                P(semid, SEM_MUTEX);
                shm->read_count++;
                if (shm->read_count == 1)
                {
                    P(semid, SEM_WRITE); /* primul cititor blocheaza scriitorii */
                }
                V(semid, SEM_MUTEX);

                printf("Cititor %d (ciclu %d, activi=%d): val=%d (ultim scriitor=%d)\n",
                       i, c + 1, shm->read_count, shm->value, shm->last_writer);
                fflush(stdout);
                usleep(100000);

                P(semid, SEM_MUTEX);
                shm->read_count--;
                if (shm->read_count == 0)
                {
                    V(semid, SEM_WRITE); /* ultimul cititor elibereaza scriitorii */
                }
                V(semid, SEM_MUTEX);

                usleep(80000);
            }

            shmdt(shm);
            _exit(0);
        }
    }

    /* Lansare scriitori */
    for (int i = 0; i < WRITERS; i++)
    {
        pid_t pid = fork();
        if (pid < 0)
        {
            perror("Eroare la fork scriitor");
            break;
        }
        if (pid == 0)
        {
            for (int c = 0; c < CYCLES; c++)
            {
                P(semid, SEM_WRITE); /* acces exclusiv la resursa partajata */

                shm->value++;
                shm->last_writer = i;
                printf("Scriitor %d (ciclu %d): a actualizat val=%d\n", i, c + 1, shm->value);
                fflush(stdout);
                usleep(140000);

                V(semid, SEM_WRITE);
                usleep(120000);
            }

            shmdt(shm);
            _exit(0);
        }
    }

    for (int i = 0; i < READERS + WRITERS; i++)
    {
        wait(NULL);
    }

    printf("\nValoare finala: %d (ultim scriitor: %d)\n", shm->value, shm->last_writer);

    shmdt(shm);
    shmctl(shmid, IPC_RMID, NULL);
    semctl(semid, 0, IPC_RMID);


    return 0;
}
