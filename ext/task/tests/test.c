#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <bits/pthreadtypes.h>
#include <time.h>
#include <unistd.h>

#define WORKER_COUNT 3
#define MAX_TASKS 100

typedef struct {
    void (*handler)(void *);
    void *arg;
} Task;

static pthread_t workers[WORKER_COUNT];
static int worker_ids[WORKER_COUNT];
static Task tasks[MAX_TASKS];


static int head = 0;
static int tail = 0;
static int task_count = 0;

static bool running = true;

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t condition = PTHREAD_COND_INITIALIZER;


static void *worker(void *arg)
{
    int id = *(int *)arg;

    printf("Worker %d started\n", id);

    while (true) {

        pthread_mutex_lock(&mutex);

        while (task_count == 0 && running) {
            pthread_cond_wait(&condition, &mutex);
        }

        if (!running && task_count == 0) {
            pthread_mutex_unlock(&mutex);
            break;
        }

        Task task = tasks[head];

        head = (head + 1) % MAX_TASKS;
        task_count--;

        pthread_mutex_unlock(&mutex);

        printf("Worker %d executing task\n", id);

        task.handler(task.arg);
    }

    printf("Worker %d stopped\n", id);

    return NULL;
}

static void start(void)
{
    for (int i = 0; i < WORKER_COUNT; i++) {

        worker_ids[i] = i + 1;

        pthread_create(
            &workers[i],
            NULL,
            worker,
            &worker_ids[i]
        );
    }
}

static bool addFunction(void (*handler)(void *), void *arg)
{
    pthread_mutex_lock(&mutex);

    if (!running || task_count == MAX_TASKS) {
        pthread_mutex_unlock(&mutex);
        return false;
    }

    tasks[tail].handler = handler;
    tasks[tail].arg = arg;

    tail = (tail + 1) % MAX_TASKS;
    task_count++;

    pthread_cond_signal(&condition);

    pthread_mutex_unlock(&mutex);

    return true;
}

static void shutdown(void)
{
    pthread_mutex_lock(&mutex);

    running = false;

    pthread_cond_broadcast(&condition);

    pthread_mutex_unlock(&mutex);

    for (int i = 0; i < WORKER_COUNT; i++) {
        pthread_join(workers[i], NULL);
    }
}

static void processTask(void *arg)
{
    const int id = *(int *)arg;
    time_t now = time(nullptr);
    char *time_str = ctime(&now);
    time_str[strcspn(time_str, "\n")] = '\0';

    printf(" [%s] Task %d processing...\n",time_str, id);

    sleep(2);

    printf("[%s] Task %d completed\n",time_str, id);
}

int main() {
    int task_ids[6] = {1, 2, 3, 4, 5, 6};

    for (int i = 0; i < 6; i++) {
        addFunction(processTask, &task_ids[i]);
    }

    start();

    shutdown();

    return 0;
}
