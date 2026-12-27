/*
 * Problema 3 - filozofi_memorie.c
 * Cei cinci filozofi, cu semafoare si memorie partajata.
 * Compilare: gcc -Wall filozofi_memorie.c -o filozofi_memorie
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
        N = 5,
        CYCLES = 3
    };

    enum State {
        THINKING = 0,
        HUNGRY   = 1,
        EATING   = 2
    };

    struct shared_table {
        enum State state[N];
        int meals[N];
    };

    int shmid = shmget(IPC_PRIVATE, sizeof(struct shared_table), IPC_CREAT | 0666);
    if (shmid == -1)
    {
        perror("Eroare la shmget");
        return 1;
    }

    struct shared_table *tbl = (struct shared_table *)shmat(shmid, NULL, 0);
    if (tbl == (struct shared_table *)-1)
    {
        perror("Eroare la shmat");
        shmctl(shmid, IPC_RMID, NULL);
        return 1;
    }

    /* N semafoare pentru filozofi (init 0) + 1 semafor mutex (index N, init 1) */
    int semid = semget(IPC_PRIVATE, N + 1, IPC_CREAT | 0666);
    if (semid == -1)
    {
        perror("Eroare la semget");
        shmdt(tbl);
        shmctl(shmid, IPC_RMID, NULL);
        return 1;
    }

    unsigned short init_vals[N + 1];
    for (int i = 0; i < N; i++)
    {
        tbl->state[i] = THINKING;
        tbl->meals[i] = 0;
        init_vals[i] = 0;
    }
    init_vals[N] = 1; /* mutex */

    union semun arg;
    arg.array = init_vals;
    if (semctl(semid, 0, SETALL, arg) == -1)
    {
        perror("Eroare la semctl SETALL");
        shmdt(tbl);
        shmctl(shmid, IPC_RMID, NULL);
        semctl(semid, 0, IPC_RMID);
        return 1;
    }

    for (int i = 0; i < N; i++)
    {
        pid_t pid = fork();
        if (pid < 0)
        {
            perror("Eroare la fork");
            break;
        }
        if (pid == 0)
        {
            int left = (i + N - 1) % N;
            int right = (i + 1) % N;

            for (int c = 0; c < CYCLES; c++)
            {
                /* Gandeste */
                printf("Filozoful %d gandeste (ciclul %d)\n", i, c + 1);
                fflush(stdout);
                usleep(100000 + (unsigned)(i * 25000));

                /* Vrea sa manance: ia furculitele atomic prin test() */
                P(semid, N);
                tbl->state[i] = HUNGRY;
                if (tbl->state[left] != EATING && tbl->state[right] != EATING)
                {
                    tbl->state[i] = EATING;
                    V(semid, i);
                }
                V(semid, N);

                P(semid, i);

                tbl->meals[i]++;
                printf("Filozoful %d MANANCA (masa %d/%d)\n", i, tbl->meals[i], CYCLES);
                fflush(stdout);
                usleep(120000);

                /* Pune furculitele jos si verifica vecinii */
                P(semid, N);
                tbl->state[i] = THINKING;

                if (tbl->state[left] == HUNGRY &&
                    tbl->state[(left + N - 1) % N] != EATING &&
                    tbl->state[(left + 1) % N] != EATING)
                {
                    tbl->state[left] = EATING;
                    V(semid, left);
                }

                if (tbl->state[right] == HUNGRY &&
                    tbl->state[(right + N - 1) % N] != EATING &&
                    tbl->state[(right + 1) % N] != EATING)
                {
                    tbl->state[right] = EATING;
                    V(semid, right);
                }
                V(semid, N);
            }

            shmdt(tbl);
            _exit(0);
        }
    }

    for (int i = 0; i < N; i++)
    {
        wait(NULL);
    }

    printf("\nRezumat mese:\n");
    for (int i = 0; i < N; i++)
    {
        printf("Filozoful %d: %d mese\n", i, tbl->meals[i]);
    }

    shmdt(tbl);
    shmctl(shmid, IPC_RMID, NULL);
    semctl(semid, 0, IPC_RMID);


    return 0;
}
