/* task extension for PHP */

#ifdef HAVE_CONFIG_H
# include <config.h>
#endif

#include "php.h"
#include "ext/standard/info.h"
#include "php_task.h"
#include "task_arginfo.h"
#include "zend_closures.h"

/* Native C libraries */
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#ifndef ZEND_PARSE_PARAMETERS_NONE
#define ZEND_PARSE_PARAMETERS_NONE() \
    ZEND_PARSE_PARAMETERS_START(0, 0) \
    ZEND_PARSE_PARAMETERS_END()
#endif

#define MAX_TASKS 100
#define MAX_WORKERS 256

static zend_class_entry *task_manager_ce;
static zend_object_handlers task_manager_handlers;


/* =========================================
 * Native structures
 * ========================================= */

typedef struct {
    void (*handler)(void *);
    void *arg;
} Task;


typedef struct ThreadPool ThreadPool;


typedef struct {
    int id;
    ThreadPool *pool;
} Worker;


struct ThreadPool {

    pthread_t *threads;
    Worker *workers;

    int worker_count;
    int created_count;

    Task tasks[MAX_TASKS];

    int head;
    int tail;
    int task_count;

    bool running;

    pthread_mutex_t mutex;
    pthread_cond_t condition;
};


typedef struct {

    ThreadPool *pool;

    zend_object std;

} TaskManagerObject;


/* =========================================
 * Native object helpers
 * ========================================= */

static TaskManagerObject *task_get_object(zend_object *obj)
{
    return (TaskManagerObject *)(
        (char *)obj - offsetof(TaskManagerObject, std)
    );
}


static zend_long task_get_worker_count(zend_object *obj)
{
    zval rv;

    zval *value = zend_read_property(
        task_manager_ce,
        obj,
        ZEND_STRL("workerCount"),
        false,
        &rv
    );

    if (Z_TYPE_P(value) != IS_LONG) {
        return 0;
    }

    return Z_LVAL_P(value);
}


/* =========================================
 * Worker thread
 * ========================================= */

static void *worker(void *arg)
{
    Worker *current = (Worker *)arg;

    ThreadPool *pool = current->pool;

    printf("Worker %d started\n", current->id);

    while (true) {

        pthread_mutex_lock(&pool->mutex);

        /* Sleep until a task becomes available */
        while (pool->task_count == 0 && pool->running) {

            pthread_cond_wait(
                &pool->condition,
                &pool->mutex
            );
        }

        /* Stop after all remaining tasks finish */
        if (!pool->running && pool->task_count == 0) {

            pthread_mutex_unlock(&pool->mutex);

            break;
        }

        /* Retrieve task from the queue */
        Task task = pool->tasks[pool->head];

        pool->head = (pool->head + 1) % MAX_TASKS;

        pool->task_count--;

        /* Release lock before execution */
        pthread_mutex_unlock(&pool->mutex);

        printf(
            "Worker %d executing task\n",
            current->id
        );

        /* Execute native function */
        task.handler(task.arg);
    }

    printf("Worker %d stopped\n", current->id);

    return nullptr;
}


/* =========================================
 * Submit native task
 * ========================================= */

static bool task_enqueue(
    ThreadPool *pool,
    void (*handler)(void *),
    void *arg
)
{
    if (pool == NULL || handler == NULL) {
        return false;
    }

    pthread_mutex_lock(&pool->mutex);

    if (!pool->running ||
        pool->task_count == MAX_TASKS) {

        pthread_mutex_unlock(&pool->mutex);

        return false;
    }

    pool->tasks[pool->tail].handler = handler;

    pool->tasks[pool->tail].arg = arg;

    pool->tail = (pool->tail + 1) % MAX_TASKS;

    pool->task_count++;

    /* Wake up a sleeping worker */
    pthread_cond_signal(&pool->condition);

    pthread_mutex_unlock(&pool->mutex);

    return true;
}


/* =========================================
 * Native thread pool shutdown
 * ========================================= */

static void task_pool_shutdown(ThreadPool *pool)
{
    if (pool == NULL) {
        return;
    }

    pthread_mutex_lock(&pool->mutex);

    pool->running = false;

    /* Wake up all sleeping workers */
    pthread_cond_broadcast(&pool->condition);

    pthread_mutex_unlock(&pool->mutex);

    /* Wait for every created thread */
    for (int i = 0; i < pool->created_count; i++) {

        pthread_join(pool->threads[i], nullptr);
    }

    pthread_mutex_destroy(&pool->mutex);

    pthread_cond_destroy(&pool->condition);

    free(pool->threads);

    free(pool->workers);

    free(pool);
}


/* =========================================
 * Native thread pool creation
 * ========================================= */

static ThreadPool *task_pool_create(int count)
{
    ThreadPool *pool = calloc(
        1,
        sizeof(ThreadPool)
    );

    if (pool == NULL) {
        return nullptr;
    }

    pool->worker_count = count;

    pool->running = true;

    pool->threads = calloc(
        count,
        sizeof(pthread_t)
    );

    pool->workers = calloc(
        count,
        sizeof(Worker)
    );

    if (pool->threads == NULL ||
        pool->workers == NULL) {

        free(pool->threads);
        free(pool->workers);
        free(pool);

        return nullptr;
    }

    if (pthread_mutex_init(
        &pool->mutex,
        NULL
    ) != 0) {

        free(pool->threads);
        free(pool->workers);
        free(pool);

        return nullptr;
    }

    if (pthread_cond_init(
        &pool->condition,
        NULL
    ) != 0) {

        pthread_mutex_destroy(&pool->mutex);

        free(pool->threads);
        free(pool->workers);
        free(pool);

        return nullptr;
    }

    /* Create workers */
    for (int i = 0; i < count; i++) {

        pool->workers[i].id = i + 1;

        pool->workers[i].pool = pool;

        int result = pthread_create(
            &pool->threads[i],
            NULL,
            worker,
            &pool->workers[i]
        );

        if (result != 0) {

            task_pool_shutdown(pool);

            return nullptr;
        }

        pool->created_count++;
    }

    return pool;
}


/* =========================================
 * Zend object creation
 * ========================================= */

static zend_object *task_create_object(
    zend_class_entry *ce
)
{
    TaskManagerObject *obj = zend_object_alloc(
        sizeof(TaskManagerObject),
        ce
    );

    obj->pool = nullptr;

    zend_object_std_init(
        &obj->std,
        ce
    );

    object_properties_init(
        &obj->std,
        ce
    );

    obj->std.handlers = &task_manager_handlers;

    return &obj->std;
}


/* =========================================
 * Zend object destruction
 * ========================================= */

static void task_free_object(zend_object *object)
{
    TaskManagerObject *obj = task_get_object(object);

    task_pool_shutdown(obj->pool);

    obj->pool = nullptr;

    zend_object_std_dtor(&obj->std);
}


/* =========================================
 * Temporary native test handler
 * ========================================= */

static void test_handler(void *arg)
{
    (void)arg;

    printf("Executing native task...\n");

    sleep(2);

    printf("Native task completed\n");
}


/* =========================================
 * PHP: TaskManager::__construct()
 * ========================================= */

PHP_METHOD(TaskManager, __construct)
{
    zend_long workers = 2;

    ZEND_PARSE_PARAMETERS_START(0, 1)
        Z_PARAM_OPTIONAL
        Z_PARAM_LONG(workers)
    ZEND_PARSE_PARAMETERS_END();

    if (workers < 1 || workers > MAX_WORKERS) {

        zend_argument_value_error(
            1,
            "must be between 1 and %d",
            MAX_WORKERS
        );

        RETURN_THROWS();
    }

    zend_update_property_long(
        task_manager_ce,
        Z_OBJ_P(ZEND_THIS),
        ZEND_STRL("workerCount"),
        workers
    );
}


/* =========================================
 * PHP: TaskManager::getWorkerCount()
 * ========================================= */

PHP_METHOD(TaskManager, getWorkerCount)
{
    ZEND_PARSE_PARAMETERS_NONE();

    zend_long count = task_get_worker_count(
        Z_OBJ_P(ZEND_THIS)
    );

    if (EG(exception)) {
        RETURN_THROWS();
    }

    RETURN_LONG(count);
}


/* =========================================
 * PHP: TaskManager::addFunction()
 * ========================================= */

PHP_METHOD(TaskManager, addFunction)
{
    zval *handler;

    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_OBJECT_OF_CLASS(
            handler,
            zend_ce_closure
        )
    ZEND_PARSE_PARAMETERS_END();

    zend_update_property(
        task_manager_ce,
        Z_OBJ_P(ZEND_THIS),
        ZEND_STRL("handler"),
        handler
    );

    php_printf("Handler registered successfully\n");
}


/* =========================================
 * PHP: TaskManager::start()
 * ========================================= */

PHP_METHOD(TaskManager, start)
{
    ZEND_PARSE_PARAMETERS_NONE();

    TaskManagerObject *obj = task_get_object(
        Z_OBJ_P(ZEND_THIS)
    );

    if (obj->pool != NULL) {

        zend_throw_error(
            nullptr,
            "TaskManager already running"
        );

        RETURN_THROWS();
    }

    zend_long count = task_get_worker_count(
        Z_OBJ_P(ZEND_THIS)
    );

    if (EG(exception)) {
        RETURN_THROWS();
    }

    if (count < 1 || count > MAX_WORKERS) {

        zend_throw_error(
            nullptr,
            "Invalid worker count"
        );

        RETURN_THROWS();
    }

    zval rv;

    zval *handler = zend_read_property(
        task_manager_ce,
        Z_OBJ_P(ZEND_THIS),
        ZEND_STRL("handler"),
        false,
        &rv
    );

    if (EG(exception)) {
        RETURN_THROWS();
    }

    if (Z_TYPE_P(handler) != IS_OBJECT ||
        !instanceof_function(
            Z_OBJCE_P(handler),
            zend_ce_closure
        )) {

        zend_throw_error(
            nullptr,
            "No handler registered"
        );

        RETURN_THROWS();
    }

    php_printf(
        "Creating " ZEND_LONG_FMT " workers...\n",
        count
    );

    /* Create native thread pool */
    obj->pool = task_pool_create((int)count);

    if (obj->pool == NULL) {

        zend_throw_error(
            nullptr,
            "Unable to create thread pool"
        );

        RETURN_THROWS();
    }

    /* Temporary native task demonstration */
    for (int i = 0; i < 6; i++) {

        task_enqueue(
            obj->pool,
            test_handler,
            nullptr
        );
    }

    php_printf("Thread pool started successfully\n");

    RETURN_TRUE;
}


/* =========================================
 * PHP: TaskManager::shutdown()
 * ========================================= */

PHP_METHOD(TaskManager, shutdown)
{
    ZEND_PARSE_PARAMETERS_NONE();

    TaskManagerObject *obj = task_get_object(
        Z_OBJ_P(ZEND_THIS)
    );

    php_printf("Shutting down TaskManager...\n");

    task_pool_shutdown(obj->pool);

    obj->pool = nullptr;

    RETURN_TRUE;
}


/* =========================================
 * PHP module initialization
 * ========================================= */

PHP_MINIT_FUNCTION(task)
{
    task_manager_ce = register_class_TaskManager();

    task_manager_ce->create_object = task_create_object;

    memcpy(
        &task_manager_handlers,
        zend_get_std_object_handlers(),
        sizeof(zend_object_handlers)
    );

    task_manager_handlers.offset =offsetof(TaskManagerObject, std);

    task_manager_handlers.free_obj =
        task_free_object;

    /* Prevent unsafe copying of native state */
    task_manager_handlers.clone_obj = nullptr;

    return SUCCESS;
}


/* =========================================
 * Test PHP functions
 * ========================================= */

PHP_FUNCTION(test1)
{
    ZEND_PARSE_PARAMETERS_NONE();

    php_printf(
        "The extension %s is loaded and working!\n",
        "task"
    );
}


PHP_FUNCTION(test2)
{
    char *var = "World";

    size_t var_len = sizeof("World") - 1;

    zend_string *retval;

    ZEND_PARSE_PARAMETERS_START(0, 1)
        Z_PARAM_OPTIONAL
        Z_PARAM_STRING(var, var_len)
    ZEND_PARSE_PARAMETERS_END();

    retval = strpprintf(
        0,
        "Hello %s",
        var
    );

    RETURN_STR(retval);
}


/* =========================================
 * Request initialization
 * ========================================= */

PHP_RINIT_FUNCTION(task)
{
#if defined(ZTS) && defined(COMPILE_DL_TASK)
    ZEND_TSRMLS_CACHE_UPDATE();
#endif

    return SUCCESS;
}


/* =========================================
 * Module information
 * ========================================= */

PHP_MINFO_FUNCTION(task)
{
    php_info_print_table_start();

    php_info_print_table_row(
        2,
        "task support",
        "enabled"
    );

    php_info_print_table_end();
}


/* =========================================
 * Module registration
 * ========================================= */

zend_module_entry task_module_entry = {

    STANDARD_MODULE_HEADER,

    "task",

    ext_functions,

    PHP_MINIT(task),

    NULL,

    PHP_RINIT(task),

    NULL,

    PHP_MINFO(task),

    PHP_TASK_VERSION,

    STANDARD_MODULE_PROPERTIES
};


#ifdef COMPILE_DL_TASK

# ifdef ZTS
ZEND_TSRMLS_CACHE_DEFINE()
# endif

ZEND_GET_MODULE(task)

#endif