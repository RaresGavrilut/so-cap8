/*
 * Problema 5 - frizer_memorie.c
 * Problema barbierului cu semafoare si memorie partajata.
 * Compilare: gcc -Wall frizer_memorie.c -o frizer_memorie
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
        CHAIRS = 3,
        NUM_CUSTOMERS = 10,
        SEM_MUTEX = 0,
        SEM_CUSTOMERS = 1,
        SEM_BARBER = 2
    };

    struct barber_shop {
        int waiting;
        int served;
        int turned_away;
        int done;
    };

    int shmid = shmget(IPC_PRIVATE, sizeof(struct barber_shop), IPC_CREAT | 0666);
    if (shmid == -1)
    {
        perror("Eroare la shmget");
        return 1;
    }

    struct barber_shop *shop = (struct barber_shop *)shmat(shmid, NULL, 0);
    if (shop == (struct barber_shop *)-1)
    {
        perror("Eroare la shmat");
        shmctl(shmid, IPC_RMID, NULL);
        return 1;
    }

    shop->waiting = 0;
    shop->served = 0;
    shop->turned_away = 0;
    shop->done = 0;

    /* 3 semafoare: SEM_MUTEX (1), SEM_CUSTOMERS (0), SEM_BARBER (0) */
    int semid = semget(IPC_PRIVATE, 3, IPC_CREAT | 0666);
    if (semid == -1)
    {
        perror("Eroare la semget");
        shmdt(shop);
        shmctl(shmid, IPC_RMID, NULL);
        return 1;
    }

    unsigned short init_vals[3] = { 1, 0, 0 };
    union semun arg;
    arg.array = init_vals;
    if (semctl(semid, 0, SETALL, arg) == -1)
    {
        perror("Eroare la semctl SETALL");
        shmdt(shop);
        shmctl(shmid, IPC_RMID, NULL);
        semctl(semid, 0, IPC_RMID);
        return 1;
    }

    /* Procesul fiu: Barbierul */
    pid_t barber_pid = fork();
    if (barber_pid < 0)
    {
        perror("Eroare la fork barbier");
        shmdt(shop);
        shmctl(shmid, IPC_RMID, NULL);
        semctl(semid, 0, IPC_RMID);
        return 1;
    }

    if (barber_pid == 0)
    {
        while (1)
        {
            P(semid, SEM_CUSTOMERS);

            P(semid, SEM_MUTEX);
            if (shop->waiting == 0 && shop->done)
            {
                V(semid, SEM_MUTEX);
                break;
            }
            shop->waiting--;
            V(semid, SEM_MUTEX);

            /* Trezeste clientul si incepe tunsul */
            V(semid, SEM_BARBER);
            printf("Barbierul: tund un client (in asteptare: %d)\n", shop->waiting);
            fflush(stdout);
            usleep(130000);

            P(semid, SEM_MUTEX);
            shop->served++;
            V(semid, SEM_MUTEX);
        }

        shmdt(shop);
        _exit(0);
    }

    /* Procesele fiu: Clientii */
    for (int i = 0; i < NUM_CUSTOMERS; i++)
    {
        usleep(50000 + (unsigned)((i % 3) * 40000));

        pid_t pid = fork();
        if (pid < 0)
        {
            perror("Eroare la fork client");
            break;
        }
        if (pid == 0)
        {
            P(semid, SEM_MUTEX);
            if (shop->waiting < CHAIRS)
            {
                shop->waiting++;
                printf("Client %d: s-a asezat (in asteptare: %d)\n", i, shop->waiting);
                fflush(stdout);

                V(semid, SEM_CUSTOMERS);
                V(semid, SEM_MUTEX);

                P(semid, SEM_BARBER);
                printf("Client %d: este tuns\n", i);
                fflush(stdout);
            }
            else
            {
                shop->turned_away++;
                printf("Client %d: salon plin, a plecat\n", i);
                fflush(stdout);
                V(semid, SEM_MUTEX);
            }

            shmdt(shop);
            _exit(0);
        }
    }

    for (int i = 0; i < NUM_CUSTOMERS; i++)
    {
        wait(NULL);
    }

    /* Marcheaza finalul si trezeste barbierul daca doarme */
    P(semid, SEM_MUTEX);
    shop->done = 1;
    V(semid, SEM_MUTEX);
    V(semid, SEM_CUSTOMERS);

    waitpid(barber_pid, NULL, 0);

    printf("\nRezumat salon: tunsi=%d, refuzati=%d\n", shop->served, shop->turned_away);

    shmdt(shop);
    shmctl(shmid, IPC_RMID, NULL);
    semctl(semid, 0, IPC_RMID);


    return 0;
}
