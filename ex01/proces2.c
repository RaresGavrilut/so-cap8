/*
 * Problema 1 - proces2.c
 * Procesul 2 din exemplul cu memorie partajata (pag. 125-126): asteapta la semafor,
 * apoi citeste datele.
 * Compilare: gcc -Wall proces2.c -o proces2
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

    int semid = semget(key, 2, IPC_CREAT | 0666);
    if (semid == -1)
    {
        perror("Eroare la semget");
        shmdt(shm);
        return 1;
    }

    while (1)
    {
        P(semid, 1); /* asteapta pana proces1 pune date in memorie */

        if (shm[0] == '\0')
        {
            V(semid, 0);
            break;
        }

        printf("Proces2 a citit: %s\n", shm);
        fflush(stdout);

        V(semid, 0); /* marcheaza memoria ca libera pentru urmatoarea scriere */
    }

    shmdt(shm);
    shmctl(shmid, IPC_RMID, NULL);
    semctl(semid, 0, IPC_RMID);


    return 0;
}
