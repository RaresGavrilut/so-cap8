/*
 * Problema 1 - proces1.c
 * Procesul 1 din exemplul cu memorie partajata (pag. 124-125): scrie datele,
 * apoi anunta procesul 2 printr-un semafor (fara asteptare activa).
 * Compilare: gcc -Wall proces1.c -o proces1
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
        key_t key = ftok(".", 'S');
    if (key == -1)
    {
        perror("Eroare la ftok");
        return 1;
    }

    int shmid = shmget(key, 1024, IPC_CREAT | 0666);
    if (shmid == -1)
    {
        perror("Eroare la shmget");
        return 1;
    }

    char *shm = (char *)shmat(shmid, NULL, 0);
    if (shm == (char *)-1)
    {
        perror("Eroare la shmat");
        return 1;
    }

    /* 2 semafoare: 0 = slot liber pt scriere (init 1), 1 = date gata pt citire (init 0) */
    int semid = semget(key, 2, IPC_CREAT | 0666);
    if (semid == -1)
    {
        perror("Eroare la semget");
        shmdt(shm);
        return 1;
    }

    union semun arg;
    arg.val = 1;
    if (semctl(semid, 0, SETVAL, arg) == -1)
    {
        perror("Eroare la semctl sem 0");
        shmdt(shm);
        return 1;
    }
    arg.val = 0;
    if (semctl(semid, 1, SETVAL, arg) == -1)
    {
        perror("Eroare la semctl sem 1");
        shmdt(shm);
        return 1;
    }

    char linie[1024];
    while (1)
    {
        P(semid, 0); /* asteapta pana memoria e libera pentru scriere */

        printf("Introdu mesaj (linie vida pt iesire): ");
        fflush(stdout);
        if (!fgets(linie, sizeof(linie), stdin))
        {
            linie[0] = '\0';
        }
        linie[strcspn(linie, "\r\n")] = '\0';

        snprintf(shm, 1024, "%s", linie);
        V(semid, 1); /* anunta proces2 ca are date de citit */

        if (linie[0] == '\0')
        {
            break;
        }
    }

    shmdt(shm);


    return 0;
}
