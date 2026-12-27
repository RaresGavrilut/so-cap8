/*
 * Problema 5 - frizer_mesaje.c
 * Problema barbierului cu semafoare si mesaje.
 * Compilare: gcc -Wall frizer_mesaje.c -o frizer_mesaje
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
        SEM_ROOM = 0,
        MSG_CUSTOMER = 1,
        MSG_DONE = 2
    };

    struct shop_msg {
        long mtype;
        int customer_id;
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

    /* Semafor numarator: capacitatea salii (CHAIRS + 1 scaun de tuns) */
    union semun arg;
    arg.val = CHAIRS + 1;
    if (semctl(semid, SEM_ROOM, SETVAL, arg) == -1)
    {
        perror("Eroare la semctl SETVAL");
        msgctl(msgid, IPC_RMID, NULL);
        semctl(semid, 0, IPC_RMID);
        return 1;
    }

    /* Procesul fiu: Barbierul */
    pid_t barber_pid = fork();
    if (barber_pid < 0)
    {
        perror("Eroare la fork barbier");
        msgctl(msgid, IPC_RMID, NULL);
        semctl(semid, 0, IPC_RMID);
        return 1;
    }

    if (barber_pid == 0)
    {
        struct shop_msg msg;
        int served = 0;

        while (1)
        {
            if (msgrcv(msgid, &msg, sizeof(msg.customer_id), 0, 0) == -1)
            {
                perror("Eroare la msgrcv");
                break;
            }

            if (msg.mtype == MSG_DONE)
            {
                break;
            }

            served++;
            printf("Barbierul: tund clientul %d (total tunsi: %d)\n", msg.customer_id, served);
            fflush(stdout);
            usleep(130000);

            /* Elibereaza locul din salon */
            V(semid, SEM_ROOM);
        }

        _exit(0);
    }

    /* Procesele fiu: Clientii */
    int turned_away = 0;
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
            struct sembuf try_enter = { SEM_ROOM, -1, IPC_NOWAIT };
            if (semop(semid, &try_enter, 1) == -1)
            {
                printf("Client %d: salon plin, a plecat\n", i);
                fflush(stdout);
                _exit(1);
            }

            struct shop_msg msg;
            msg.mtype = MSG_CUSTOMER;
            msg.customer_id = i;

            printf("Client %d: a intrat in salon si asteapta\n", i);
            fflush(stdout);

            if (msgsnd(msgid, &msg, sizeof(msg.customer_id), 0) == -1)
            {
                perror("Eroare la msgsnd");
                V(semid, SEM_ROOM);
                _exit(1);
            }

            _exit(0);
        }
    }

    for (int i = 0; i < NUM_CUSTOMERS; i++)
    {
        int status = 0;
        wait(&status);
        if (WIFEXITED(status) && WEXITSTATUS(status) == 1)
        {
            turned_away++;
        }
    }

    /* Trimite mesaj de inchidere catre barbier */
    struct shop_msg done_msg = { MSG_DONE, -1 };
    msgsnd(msgid, &done_msg, sizeof(done_msg.customer_id), 0);
    waitpid(barber_pid, NULL, 0);

    printf("\nRezumat salon: clienti refuzati=%d\n", turned_away);

    msgctl(msgid, IPC_RMID, NULL);
    semctl(semid, 0, IPC_RMID);


    return 0;
}
