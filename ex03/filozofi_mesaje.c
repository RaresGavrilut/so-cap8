/*
 * Problema 3 - filozofi_mesaje.c
 * Cei cinci filozofi, cu semafoare si mesaje.
 * Compilare: gcc -Wall filozofi_mesaje.c -o filozofi_mesaje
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
        CYCLES = 3,
        SEM_ROOM = 0
    };

    struct fork_msg {
        long mtype;
        int fork_id;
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

    /* Cel mult N - 1 filozofi pot incerca sa ia furculite simultan (previne deadlock-ul) */
    union semun arg;
    arg.val = N - 1;
    if (semctl(semid, SEM_ROOM, SETVAL, arg) == -1)
    {
        perror("Eroare la semctl SETVAL");
        msgctl(msgid, IPC_RMID, NULL);
        semctl(semid, 0, IPC_RMID);
        return 1;
    }

    /* Fiecare furculita i este reprezentata initial ca un mesaj cu mtype = i + 1 */
    for (int i = 0; i < N; i++)
    {
        struct fork_msg fmsg;
        fmsg.mtype = i + 1;
        fmsg.fork_id = i;
        if (msgsnd(msgid, &fmsg, sizeof(fmsg.fork_id), 0) == -1)
        {
            perror("Eroare la msgsnd furculita");
            msgctl(msgid, IPC_RMID, NULL);
            semctl(semid, 0, IPC_RMID);
            return 1;
        }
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
            int left = i;
            int right = (i + 1) % N;
            struct fork_msg fmsg;

            for (int c = 0; c < CYCLES; c++)
            {
                printf("Filozoful %d gandeste (ciclul %d)\n", i, c + 1);
                fflush(stdout);
                usleep(100000 + (unsigned)(i * 20000));

                /* Intra in sala (semafor numarator N-1) */
                P(semid, SEM_ROOM);

                /* Ia furculita stanga si dreapta din coada de mesaje */
                if (msgrcv(msgid, &fmsg, sizeof(fmsg.fork_id), left + 1, 0) == -1)
                {
                    perror("Eroare la msgrcv stanga");
                    _exit(1);
                }
                if (msgrcv(msgid, &fmsg, sizeof(fmsg.fork_id), right + 1, 0) == -1)
                {
                    perror("Eroare la msgrcv dreapta");
                    _exit(1);
                }

                printf("Filozoful %d MANANCA (furculitele %d si %d, masa %d/%d)\n",
                       i, left, right, c + 1, CYCLES);
                fflush(stdout);
                usleep(120000);

                /* Returneaza furculitele in coada */
                fmsg.mtype = left + 1;
                fmsg.fork_id = left;
                msgsnd(msgid, &fmsg, sizeof(fmsg.fork_id), 0);

                fmsg.mtype = right + 1;
                fmsg.fork_id = right;
                msgsnd(msgid, &fmsg, sizeof(fmsg.fork_id), 0);

                /* Elibereaza locul din sala */
                V(semid, SEM_ROOM);
            }

            _exit(0);
        }
    }

    for (int i = 0; i < N; i++)
    {
        wait(NULL);
    }

    msgctl(msgid, IPC_RMID, NULL);
    semctl(semid, 0, IPC_RMID);


    return 0;
}
