/*
 * Problema 4 - cititori_scriitori_fisiere.c
 * Cititori/scriitori cu semafoare si fisiere.
 * Compilare: gcc -Wall cititori_scriitori_fisiere.c -o cititori_scriitori_fisiere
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

    const char *filename = "resursa_cs.txt";

    FILE *init_fp = fopen(filename, "w");
    if (!init_fp)
    {
        perror("Eroare la initializarea fisierului");
        return 1;
    }
    fprintf(init_fp, "valoare_initiala=0\n");
    fclose(init_fp);

    /* Contorul de cititori activi in memorie partajata (IPC_PRIVATE) */
    int shmid = shmget(IPC_PRIVATE, sizeof(int), IPC_CREAT | 0666);
    if (shmid == -1)
    {
        perror("Eroare la shmget");
        unlink(filename);
        return 1;
    }

    int *read_count = (int *)shmat(shmid, NULL, 0);
    if (read_count == (int *)-1)
    {
        perror("Eroare la shmat");
        shmctl(shmid, IPC_RMID, NULL);
        unlink(filename);
        return 1;
    }
    *read_count = 0;

    /* 2 semafoare: SEM_MUTEX (init 1) pt read_count, SEM_WRITE (init 1) pt acces exclusiv la fisier */
    int semid = semget(IPC_PRIVATE, 2, IPC_CREAT | 0666);
    if (semid == -1)
    {
        perror("Eroare la semget");
        shmdt(read_count);
        shmctl(shmid, IPC_RMID, NULL);
        unlink(filename);
        return 1;
    }

    unsigned short init_vals[2] = { 1, 1 };
    union semun arg;
    arg.array = init_vals;
    if (semctl(semid, 0, SETALL, arg) == -1)
    {
        perror("Eroare la semctl SETALL");
        shmdt(read_count);
        shmctl(shmid, IPC_RMID, NULL);
        semctl(semid, 0, IPC_RMID);
        unlink(filename);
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
                (*read_count)++;
                if (*read_count == 1)
                {
                    P(semid, SEM_WRITE); /* primul cititor blocheaza scriitorii */
                }
                V(semid, SEM_MUTEX);

                FILE *fp = fopen(filename, "r");
                if (fp)
                {
                    char linie[256] = "";
                    if (fgets(linie, sizeof(linie), fp))
                    {
                        printf("Cititor %d (ciclu %d, activi=%d): %s", i, c + 1, *read_count, linie);
                        fflush(stdout);
                    }
                    fclose(fp);
                }
                usleep(100000);

                P(semid, SEM_MUTEX);
                (*read_count)--;
                if (*read_count == 0)
                {
                    V(semid, SEM_WRITE); /* ultimul cititor elibereaza scriitorii */
                }
                V(semid, SEM_MUTEX);

                usleep(80000);
            }

            shmdt(read_count);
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
                P(semid, SEM_WRITE); /* acces exclusiv la fisier */

                FILE *fp = fopen(filename, "r+");
                if (!fp)
                {
                    fp = fopen(filename, "w+");
                }
                if (fp)
                {
                    int val = 0;
                    fscanf(fp, "valoare_initiala=%d", &val);
                    val++;
                    rewind(fp);
                    fprintf(fp, "valoare_initiala=%d (scriitor %d, ciclu %d)\n", val, i, c + 1);
                    fflush(fp);
                    printf("Scriitor %d a actualizat fisierul -> %d\n", i, val);
                    fflush(stdout);
                    fclose(fp);
                }
                usleep(140000);

                V(semid, SEM_WRITE);
                usleep(120000);
            }

            shmdt(read_count);
            _exit(0);
        }
    }

    for (int i = 0; i < READERS + WRITERS; i++)
    {
        wait(NULL);
    }

    shmdt(read_count);
    shmctl(shmid, IPC_RMID, NULL);
    semctl(semid, 0, IPC_RMID);
    unlink(filename);


    return 0;
}
